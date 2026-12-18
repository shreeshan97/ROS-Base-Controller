#include "self_test/self_test.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board/pins.h"
#include "driver/usb_serial_jtag.h"
#include "encoder/encoder.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "imu/imu.h"
#include "tb6612/tb6612.h"
#include "ws2812/ws2812.h"

#define CLI_BUF_SIZE       256
#define LED_STEP_MS        1000  /* hold each WS2812 color for visibility */
#define MOTOR_PWM_TEST     150   /* ~59 % duty: enough to spin, limits stall current */
#define MOTOR_SPINUP_MS    500
#define MOTOR_SAMPLE_MS    2000
#define ENCODER_SAMPLE_MS  2000

typedef struct {
    bool imu_ok;
    bool led_ok;
    bool motor_ok;
} test_results_t;

static double counts_to_rpm(int32_t counts, int64_t duration_us)
{
    if (duration_us <= 0) {
        return 0.0;
    }
    double revs = (double)counts / (double)BOARD_ENCODER_COUNTS_PER_OUTPUT_REV;
    double seconds = (double)duration_us / 1000000.0;
    return revs / seconds * 60.0;
}

/* Ramp motor duty to limit inrush current on the 5V PD rail. */
static void ramp_motor(tb6612_motor_t motor, int target, int duration_ms)
{
    int steps = 20;
    for (int i = 1; i <= steps; i++) {
        int duty = target * i / steps;
        tb6612_set_speed(motor, duty);
        vTaskDelay(pdMS_TO_TICKS(duration_ms / steps));
    }
}

/* Measure counts over duration_ms while the motor is already spinning.
 * Resetting mid-spin loses time, so sample a delta between two snapshots. */
static void sample_counts(const char *label, encoder_id_t id, int duration_ms,
                          int32_t *out_counts, double *out_rpm)
{
    int32_t c0 = encoder_get_count(id);
    uint32_t calls0 = encoder_get_isr_calls(id);
    int64_t t0 = esp_timer_get_time();
    vTaskDelay(pdMS_TO_TICKS(duration_ms));
    int64_t dt = esp_timer_get_time() - t0;
    int32_t c = encoder_get_count(id) - c0;
    uint32_t calls = encoder_get_isr_calls(id) - calls0;
    double rpm = counts_to_rpm(c, dt);
    printf("  %s: counts=%ld over %d ms (%.1f counts/s) -> %.1f RPM (isr=%lu)\n",
           label, (long)c, duration_ms, (double)c * 1000000.0 / (double)dt, rpm,
           (unsigned long)calls);
    if (out_counts) {
        *out_counts = c;
    }
    if (out_rpm) {
        *out_rpm = rpm;
    }
}

static bool test_led(void)
{
    printf("[LED] WS2812 test (GPIO%d): R -> G -> B -> W -> off\n",
           BOARD_WS2812_DIN_GPIO);
    esp_err_t err = ws2812_init();
    if (err != ESP_OK) {
        printf("[LED] FAIL: init: %s\n", esp_err_to_name(err));
        return false;
    }

    struct {
        const char *name;
        uint8_t r, g, b;
    } steps[] = {
        { "red",   255, 0, 0 },
        { "green", 0, 255, 0 },
        { "blue",  0, 0, 255 },
        { "white", 255, 255, 255 },
        { "off",   0, 0, 0 },
    };
    for (size_t i = 0; i < sizeof(steps) / sizeof(steps[0]); i++) {
        printf("  %s\n", steps[i].name);
        err = ws2812_set_rgb(steps[i].r, steps[i].g, steps[i].b);
        if (err != ESP_OK) {
            printf("[LED] FAIL: set_rgb: %s\n", esp_err_to_name(err));
            ws2812_set_rgb(0, 0, 0);
            return false;
        }
        vTaskDelay(pdMS_TO_TICKS(LED_STEP_MS));
    }
    ws2812_set_rgb(0, 0, 0);
    printf("[LED] PASS (visually verify colors if LED is connected)\n");
    return true;
}

static bool test_imu(void)
{
    printf("[IMU] Scanning I2C bus (SDA=GPIO%d, SCL=GPIO%d)\n",
           BOARD_IMU_SDA_GPIO, BOARD_IMU_SCL_GPIO);
    esp_err_t err = imu_init();
    if (err != ESP_OK) {
        printf("[IMU] FAIL: init: %s\n", esp_err_to_name(err));
        return false;
    }
    err = imu_scan();
    if (err != ESP_OK) {
        printf("[IMU] FAIL: no I2C device found (check wiring/power/pull-ups)\n");
        return false;
    }
    printf("[IMU] PASS (device(s) acknowledged on I2C)\n");
    return true;
}

static bool test_motors(void)
{
    printf("[MOTOR] TB6612 + encoder test. Wheel must spin freely (lift the robot).\n");
    printf("  Config: %.0f counts/output-rev (%.0f CPR shaft x %.0f:1 gear), "
           "target %.0f RPM at 100%% PWM\n",
           BOARD_ENCODER_COUNTS_PER_OUTPUT_REV,
           BOARD_ENCODER_COUNTS_PER_SHAFT_REV,
           BOARD_ENCODER_GEAR_RATIO,
           BOARD_MOTOR_NOMINAL_RPM);

    esp_err_t err = tb6612_init();
    if (err != ESP_OK) {
        printf("[MOTOR] FAIL: tb6612_init: %s\n", esp_err_to_name(err));
        return false;
    }
    err = encoder_init();
    if (err != ESP_OK) {
        printf("[MOTOR] FAIL: encoder_init: %s\n", esp_err_to_name(err));
        tb6612_stop_all();
        return false;
    }

    const struct {
        tb6612_motor_t motor;
        encoder_id_t enc;
        const char *name;
    } motors[] = {
        { TB6612_MOTOR_LEFT,  ENCODER_LEFT,  "LEFT " },
        { TB6612_MOTOR_RIGHT, ENCODER_RIGHT, "RIGHT" },
    };

    bool ok = true;
    for (size_t i = 0; i < sizeof(motors) / sizeof(motors[0]); i++) {
        int32_t fwd = 0, rev = 0;

        printf("  %s forward @ PWM=%d\n", motors[i].name, MOTOR_PWM_TEST);
        encoder_reset(motors[i].enc);
        ramp_motor(motors[i].motor, MOTOR_PWM_TEST, 300);
        vTaskDelay(pdMS_TO_TICKS(MOTOR_SPINUP_MS));
        sample_counts("forward", motors[i].enc, MOTOR_SAMPLE_MS, &fwd, NULL);
        tb6612_stop(motors[i].motor);
        vTaskDelay(pdMS_TO_TICKS(300));

        printf("  %s reverse @ PWM=%d\n", motors[i].name, MOTOR_PWM_TEST);
        encoder_reset(motors[i].enc);
        ramp_motor(motors[i].motor, -MOTOR_PWM_TEST, 300);
        vTaskDelay(pdMS_TO_TICKS(MOTOR_SPINUP_MS));
        sample_counts("reverse", motors[i].enc, MOTOR_SAMPLE_MS, &rev, NULL);
        tb6612_stop(motors[i].motor);
        vTaskDelay(pdMS_TO_TICKS(300));

        if (fwd > 0 && rev < 0) {
            printf("  %s encoder direction: OK\n", motors[i].name);
        } else if (fwd < 0 && rev > 0) {
            printf("  %s FAIL: encoder sign inverted (swap A/B)\n", motors[i].name);
            ok = false;
        } else {
            printf("  %s FAIL: no encoder feedback or motor did not spin\n", motors[i].name);
            ok = false;
        }
    }

    tb6612_stop_all();
    printf("[MOTOR] %s\n", ok ? "PASS" : "FAIL");
    return ok;
}

static bool test_rpm_full(void)
{
    printf("[RPM] Full-speed check (PWM=255, target %.0f RPM)\n",
           BOARD_MOTOR_NOMINAL_RPM);
    esp_err_t err = tb6612_init();
    if (err != ESP_OK) {
        printf("[RPM] FAIL: tb6612_init: %s\n", esp_err_to_name(err));
        return false;
    }
    err = encoder_init();
    if (err != ESP_OK) {
        printf("[RPM] FAIL: encoder_init: %s\n", esp_err_to_name(err));
        return false;
    }

    const struct {
        tb6612_motor_t motor;
        encoder_id_t enc;
        const char *name;
    } motors[] = {
        { TB6612_MOTOR_LEFT,  ENCODER_LEFT,  "LEFT " },
        { TB6612_MOTOR_RIGHT, ENCODER_RIGHT, "RIGHT" },
    };
    bool ok = true;
    for (size_t i = 0; i < sizeof(motors) / sizeof(motors[0]); i++) {
        encoder_reset(motors[i].enc);
        ramp_motor(motors[i].motor, 255, 400);
        vTaskDelay(pdMS_TO_TICKS(500));
        int32_t c = 0;
        double rpm = 0.0;
        sample_counts(motors[i].name, motors[i].enc, 2000, &c, &rpm);
        tb6612_stop(motors[i].motor);
        vTaskDelay(pdMS_TO_TICKS(300));
        if (rpm < BOARD_MOTOR_NOMINAL_RPM * 0.5f || rpm > BOARD_MOTOR_NOMINAL_RPM * 1.5f) {
            ok = false;
        }
    }
    tb6612_stop_all();
    printf("[RPM] %s\n", ok ? "PASS (within 50-150% of nominal)" : "FAIL (outside 50-150% of nominal)");
    return ok;
}

static void test_calibrate(void)
{
    if (encoder_init() != ESP_OK) {
        printf("[CAL] encoder init failed\n");
        return;
    }
    encoder_reset(ENCODER_LEFT);
    encoder_reset(ENCODER_RIGHT);
    printf("[CAL] Turn EACH wheel exactly 1 full output revolution by hand now (20 s)...\n");
    fflush(stdout);
    for (int i = 0; i < 20; i++) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        printf("[CAL] t=%2ds left=%ld right=%ld\n", i + 1,
               (long)encoder_get_count(ENCODER_LEFT),
               (long)encoder_get_count(ENCODER_RIGHT));
        fflush(stdout);
    }
    printf("[CAL] final left_counts=%ld right_counts=%ld (expected one output rev = %.0f)\n",
           (long)encoder_get_count(ENCODER_LEFT),
           (long)encoder_get_count(ENCODER_RIGHT),
           BOARD_ENCODER_COUNTS_PER_OUTPUT_REV);
    fflush(stdout);
}

static bool test_encoder_passive(void)
{
    printf("[ENCODER] Passive test for %d ms (spin wheels by hand or run motor test)\n",
           ENCODER_SAMPLE_MS);
    esp_err_t err = encoder_init();
    if (err != ESP_OK) {
        printf("[ENCODER] FAIL: init: %s\n", esp_err_to_name(err));
        return false;
    }

    encoder_reset(ENCODER_LEFT);
    encoder_reset(ENCODER_RIGHT);
    int64_t t0 = esp_timer_get_time();
    vTaskDelay(pdMS_TO_TICKS(ENCODER_SAMPLE_MS));
    int64_t dt = esp_timer_get_time() - t0;
    int32_t l = encoder_get_count(ENCODER_LEFT);
    int32_t r = encoder_get_count(ENCODER_RIGHT);
    printf("  left : counts=%ld (%.1f counts/s -> %.1f RPM)\n",
           (long)l, (double)l * 1000000.0 / (double)dt, counts_to_rpm(l, dt));
    printf("  right: counts=%ld (%.1f counts/s -> %.1f RPM)\n",
           (long)r, (double)r * 1000000.0 / (double)dt, counts_to_rpm(r, dt));
    return true;
}

static test_results_t test_all(void)
{
    test_results_t res = {0};
    printf("\n===== Self test start =====\n");
    res.imu_ok = test_imu();
    res.led_ok = test_led();
    res.motor_ok = test_motors();
    tb6612_stop_all();
    ws2812_set_rgb(0, 0, 0);
    printf("\n===== Summary =====\n");
    printf("  IMU     : %s\n", res.imu_ok ? "PASS" : "FAIL");
    printf("  WS2812  : %s\n", res.led_ok ? "PASS" : "FAIL");
    printf("  MOTOR   : %s\n", res.motor_ok ? "PASS" : "FAIL");
    printf("  OVERALL : %s\n",
           (res.imu_ok && res.led_ok && res.motor_ok) ? "PASS" : "FAIL");
    return res;
}

static void print_help(void)
{
    printf("\nCommands:\n"
           "  help     - show this help\n"
           "  scan     - scan I2C bus and identify IMU\n"
           "  led      - cycle WS2812 colors\n"
           "  motor    - spin motors forward/reverse and check encoders\n"
           "  encoder  - passive encoder reading (2 s)\n"
           "  rpm      - full-speed PWM=255 RPM check\n"
           "  cal      - 20 s live count window for 1-rev hand calibration\n"
           "  selftest - run all checks\n"
           "  stop     - stop both motors\n");
}

static void handle_command(char *line)
{
    while (*line && isspace((unsigned char)*line)) {
        line++;
    }
    size_t len = strlen(line);
    while (len > 0 && isspace((unsigned char)line[len - 1])) {
        line[--len] = '\0';
    }
    if (len == 0) {
        return;
    }

    if (strcmp(line, "help") == 0) {
        print_help();
    } else if (strcmp(line, "scan") == 0) {
        if (imu_init() == ESP_OK) {
            imu_scan();
        } else {
            printf("IMU init failed\n");
        }
    } else if (strcmp(line, "led") == 0) {
        test_led();
    } else if (strcmp(line, "motor") == 0) {
        test_motors();
    } else if (strcmp(line, "encoder") == 0) {
        test_encoder_passive();
    } else if (strcmp(line, "rpm") == 0) {
        test_rpm_full();
    } else if (strcmp(line, "cal") == 0) {
        test_calibrate();
    } else if (strcmp(line, "selftest") == 0) {
        test_all();
    } else if (strcmp(line, "stop") == 0) {
        tb6612_stop_all();
        printf("motors stopped\n");
    } else {
        printf("Unknown command '%s' (try 'help')\n", line);
    }
    fflush(stdout);
}

void self_test_start_cli(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    usb_serial_jtag_driver_config_t cfg = {
        .rx_buffer_size = CLI_BUF_SIZE,
        .tx_buffer_size = CLI_BUF_SIZE,
    };
    esp_err_t err = usb_serial_jtag_driver_install(&cfg);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGW("selftest", "usb_serial_jtag_driver_install: %s", esp_err_to_name(err));
    }

    printf("\nROS-Base-Controller self-test firmware\n"
           "Board: ESP32-C3, N20 %.0f RPM target\n",
           BOARD_MOTOR_NOMINAL_RPM);
    print_help();

    char line[CLI_BUF_SIZE];
    size_t pos = 0;
    while (1) {
        uint8_t buf[32];
        int n = usb_serial_jtag_read_bytes(buf, sizeof(buf), pdMS_TO_TICKS(20));
        for (int i = 0; i < n; i++) {
            char c = (char)buf[i];
            if (c == '\r' || c == '\n') {
                if (pos > 0) {
                    line[pos] = '\0';
                    handle_command(line);
                    pos = 0;
                }
            } else if (c == 0x7f || c == '\b') {
                if (pos > 0) {
                    pos--;
                }
            } else if (pos < sizeof(line) - 1) {
                line[pos++] = c;
            }
        }
    }
}
