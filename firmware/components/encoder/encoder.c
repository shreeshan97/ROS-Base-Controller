#include "encoder/encoder.h"

#include "board/pins.h"
#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"

static const char *TAG = "encoder";

typedef struct {
    gpio_num_t a;
    gpio_num_t b;
    int8_t sign;
    volatile int32_t count;
    volatile uint8_t last_state;
    volatile uint32_t isr_calls;
} encoder_hw_t;

static encoder_hw_t s_enc[2] = {
    [ENCODER_LEFT] = {
        .a = BOARD_LEFT_ENC_A_GPIO,
        .b = BOARD_LEFT_ENC_B_GPIO,
        .sign = BOARD_ENCODER_LEFT_SIGN,
    },
    [ENCODER_RIGHT] = {
        .a = BOARD_RIGHT_ENC_A_GPIO,
        .b = BOARD_RIGHT_ENC_B_GPIO,
        .sign = BOARD_ENCODER_RIGHT_SIGN,
    },
};

/* Indexed by (prev_state << 2) | new_state, state = (A << 1) | B.
 * Kept in DRAM because it is read from the ISR. */
static const DRAM_ATTR int8_t s_quad_table[16] = {
    /* 00 -> */  0, -1, +1,  0,
    /* 01 -> */ +1,  0,  0, -1,
    /* 10 -> */ -1,  0,  0, +1,
    /* 11 -> */  0, +1, -1,  0,
};

static bool s_initialized = false;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

static void IRAM_ATTR encoder_isr(void *arg)
{
    encoder_hw_t *enc = (encoder_hw_t *)arg;
    uint8_t cur = (uint8_t)((gpio_get_level(enc->a) << 1) | gpio_get_level(enc->b));
    uint8_t prev = enc->last_state;
    int8_t delta = s_quad_table[(prev << 2) | cur];

    portENTER_CRITICAL_ISR(&s_mux);
    enc->last_state = cur;
    enc->count += delta * enc->sign;
    enc->isr_calls++;
    portEXIT_CRITICAL_ISR(&s_mux);
}

static esp_err_t config_pin(gpio_num_t pin)
{
    gpio_config_t io = {
        .pin_bit_mask = 1ULL << pin,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE,
    };
    return gpio_config(&io);
}

esp_err_t encoder_init(void)
{
    if (s_initialized) {
        return ESP_OK;
    }

    /* Install ISR service if not already installed by another module. */
    esp_err_t err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "gpio_install_isr_service failed: %s", esp_err_to_name(err));
        return err;
    }

    for (int i = 0; i < 2; i++) {
        encoder_hw_t *enc = &s_enc[i];
        ESP_RETURN_ON_ERROR(config_pin(enc->a), TAG, "config pin %d failed", enc->a);
        ESP_RETURN_ON_ERROR(config_pin(enc->b), TAG, "config pin %d failed", enc->b);
        enc->count = 0;
        enc->isr_calls = 0;
        enc->last_state =
            (uint8_t)((gpio_get_level(enc->a) << 1) | gpio_get_level(enc->b));
        ESP_RETURN_ON_ERROR(gpio_isr_handler_add(enc->a, encoder_isr, enc), TAG,
                            "isr add %d failed", enc->a);
        ESP_RETURN_ON_ERROR(gpio_isr_handler_add(enc->b, encoder_isr, enc), TAG,
                            "isr add %d failed", enc->b);
    }

    s_initialized = true;
    ESP_LOGI(TAG, "initialized (L: GPIO%d/%d, R: GPIO%d/%d)",
             BOARD_LEFT_ENC_A_GPIO, BOARD_LEFT_ENC_B_GPIO,
             BOARD_RIGHT_ENC_A_GPIO, BOARD_RIGHT_ENC_B_GPIO);
    return ESP_OK;
}

int32_t encoder_get_count(encoder_id_t id)
{
    if (id != ENCODER_LEFT && id != ENCODER_RIGHT) {
        return 0;
    }
    portENTER_CRITICAL(&s_mux);
    int32_t v = s_enc[id].count;
    portEXIT_CRITICAL(&s_mux);
    return v;
}

uint32_t encoder_get_isr_calls(encoder_id_t id)
{
    if (id != ENCODER_LEFT && id != ENCODER_RIGHT) {
        return 0;
    }
    portENTER_CRITICAL(&s_mux);
    uint32_t v = s_enc[id].isr_calls;
    portEXIT_CRITICAL(&s_mux);
    return v;
}

void encoder_reset(encoder_id_t id)
{
    if (id != ENCODER_LEFT && id != ENCODER_RIGHT) {
        return;
    }
    portENTER_CRITICAL(&s_mux);
    s_enc[id].count = 0;
    s_enc[id].isr_calls = 0;
    s_enc[id].last_state =
        (uint8_t)((gpio_get_level(s_enc[id].a) << 1) | gpio_get_level(s_enc[id].b));
    portEXIT_CRITICAL(&s_mux);
}
