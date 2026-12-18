#include "tb6612/tb6612.h"

#include "board/pins.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "tb6612";

#define TB6612_PWM_FREQ_HZ   20000
#define TB6612_PWM_RES       LEDC_TIMER_10_BIT
#define TB6612_PWM_MAX_DUTY  ((1 << 10) - 1)

typedef struct {
    gpio_num_t in1;
    gpio_num_t in2;
    gpio_num_t pwm;
    ledc_channel_t channel;
} motor_hw_t;

static const motor_hw_t s_motors[2] = {
    [TB6612_MOTOR_LEFT] = {
        .in1 = BOARD_MOTOR_A_IN1_GPIO,
        .in2 = BOARD_MOTOR_A_IN2_GPIO,
        .pwm = BOARD_MOTOR_A_PWM_GPIO,
        .channel = LEDC_CHANNEL_0,
    },
    [TB6612_MOTOR_RIGHT] = {
        .in1 = BOARD_MOTOR_B_IN1_GPIO,
        .in2 = BOARD_MOTOR_B_IN2_GPIO,
        .pwm = BOARD_MOTOR_B_PWM_GPIO,
        .channel = LEDC_CHANNEL_1,
    },
};

static bool s_initialized = false;

static esp_err_t set_duty(const motor_hw_t *hw, int speed)
{
    int mag = speed < 0 ? -speed : speed;
    if (mag > 255) {
        mag = 255;
    }
    uint32_t duty = (uint32_t)mag * TB6612_PWM_MAX_DUTY / 255;
    return ledc_set_duty(LEDC_LOW_SPEED_MODE, hw->channel, duty) == ESP_OK
               ? ledc_update_duty(LEDC_LOW_SPEED_MODE, hw->channel)
               : ESP_FAIL;
}

esp_err_t tb6612_init(void)
{
    if (s_initialized) {
        return ESP_OK;
    }

    for (int i = 0; i < 2; i++) {
        gpio_config_t io = {
            .pin_bit_mask = (1ULL << s_motors[i].in1) | (1ULL << s_motors[i].in2),
            .mode = GPIO_MODE_OUTPUT,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        ESP_RETURN_ON_ERROR(gpio_config(&io), TAG, "gpio_config failed");
        ESP_RETURN_ON_ERROR(gpio_set_level(s_motors[i].in1, 0), TAG, "gpio_set_level failed");
        ESP_RETURN_ON_ERROR(gpio_set_level(s_motors[i].in2, 0), TAG, "gpio_set_level failed");
    }

    ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = TB6612_PWM_RES,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = TB6612_PWM_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_RETURN_ON_ERROR(ledc_timer_config(&timer), TAG, "ledc_timer_config failed");

    for (int i = 0; i < 2; i++) {
        ledc_channel_config_t ch = {
            .gpio_num = s_motors[i].pwm,
            .speed_mode = LEDC_LOW_SPEED_MODE,
            .channel = s_motors[i].channel,
            .intr_type = LEDC_INTR_DISABLE,
            .timer_sel = LEDC_TIMER_0,
            .duty = 0,
            .hpoint = 0,
        };
        ESP_RETURN_ON_ERROR(ledc_channel_config(&ch), TAG, "ledc_channel_config failed");
    }

    s_initialized = true;
    ESP_LOGI(TAG, "initialized (PWM %d Hz, 10-bit)", TB6612_PWM_FREQ_HZ);
    return ESP_OK;
}

esp_err_t tb6612_set_speed(tb6612_motor_t motor, int speed)
{
    ESP_RETURN_ON_FALSE(motor == TB6612_MOTOR_LEFT || motor == TB6612_MOTOR_RIGHT,
                        ESP_ERR_INVALID_ARG, TAG, "invalid motor");
    ESP_RETURN_ON_FALSE(s_initialized, ESP_ERR_INVALID_STATE, TAG, "not initialized");

    if (speed > 255) {
        speed = 255;
    } else if (speed < -255) {
        speed = -255;
    }

    const motor_hw_t *hw = &s_motors[motor];

    if (speed == 0) {
        return tb6612_stop(motor);
    }

    /* Forward: IN1=1, IN2=0. Reverse: IN1=0, IN2=1 (coast stop when both 0). */
    int forward = speed > 0;
    ESP_RETURN_ON_ERROR(gpio_set_level(hw->in1, forward ? 1 : 0), TAG, "in1 set failed");
    ESP_RETURN_ON_ERROR(gpio_set_level(hw->in2, forward ? 0 : 1), TAG, "in2 set failed");
    return set_duty(hw, speed);
}

esp_err_t tb6612_stop(tb6612_motor_t motor)
{
    ESP_RETURN_ON_FALSE(motor == TB6612_MOTOR_LEFT || motor == TB6612_MOTOR_RIGHT,
                        ESP_ERR_INVALID_ARG, TAG, "invalid motor");
    const motor_hw_t *hw = &s_motors[motor];

    esp_err_t err = set_duty(hw, 0);
    ESP_RETURN_ON_ERROR(err, TAG, "duty set failed");
    ESP_RETURN_ON_ERROR(gpio_set_level(hw->in1, 0), TAG, "in1 set failed");
    ESP_RETURN_ON_ERROR(gpio_set_level(hw->in2, 0), TAG, "in2 set failed");
    return ESP_OK;
}

esp_err_t tb6612_stop_all(void)
{
    esp_err_t err = tb6612_stop(TB6612_MOTOR_LEFT);
    esp_err_t err2 = tb6612_stop(TB6612_MOTOR_RIGHT);
    return err != ESP_OK ? err : err2;
}
