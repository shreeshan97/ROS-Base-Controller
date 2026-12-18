#include "ws2812/ws2812.h"

#include "board/pins.h"
#include "driver/rmt_encoder.h"
#include "driver/rmt_tx.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "ws2812";

/* RMT resolution 10 MHz -> 100 ns per tick. WS2812B timing tolerances are
 * roughly +/-150 ns, so tick-quantized values below are safe. */
#define WS2812_RMT_RES_HZ      10000000
#define WS2812_T0H_TICKS       4   /* 400 ns */
#define WS2812_T0L_TICKS       8   /* 800 ns */
#define WS2812_T1H_TICKS       9   /* 900 ns */
#define WS2812_T1L_TICKS       6   /* 600 ns */
#define WS2812_RESET_US        300

static rmt_channel_handle_t s_chan = NULL;
static rmt_encoder_handle_t s_encoder = NULL;
static bool s_initialized = false;

esp_err_t ws2812_init(void)
{
    if (s_initialized) {
        return ESP_OK;
    }

    rmt_tx_channel_config_t chan_cfg = {
        .gpio_num = BOARD_WS2812_DIN_GPIO,
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = WS2812_RMT_RES_HZ,
        .mem_block_symbols = 48,
        .trans_queue_depth = 4,
        .flags.init_level = 0,
    };
    ESP_RETURN_ON_ERROR(rmt_new_tx_channel(&chan_cfg, &s_chan), TAG,
                        "rmt_new_tx_channel failed");

    rmt_bytes_encoder_config_t bytes_cfg = {
        /* WS2812 line idles low: each bit is a high pulse followed by low. */
        .bit0 = {
            .level0 = 1,
            .duration0 = WS2812_T0H_TICKS,
            .level1 = 0,
            .duration1 = WS2812_T0L_TICKS,
        },
        .bit1 = {
            .level0 = 1,
            .duration0 = WS2812_T1H_TICKS,
            .level1 = 0,
            .duration1 = WS2812_T1L_TICKS,
        },
        .flags.msb_first = 1,
    };
    esp_err_t err = rmt_new_bytes_encoder(&bytes_cfg, &s_encoder);
    if (err != ESP_OK) {
        rmt_del_channel(s_chan);
        s_chan = NULL;
        return err;
    }

    err = rmt_enable(s_chan);
    if (err != ESP_OK) {
        rmt_del_encoder(s_encoder);
        rmt_del_channel(s_chan);
        s_encoder = NULL;
        s_chan = NULL;
        return err;
    }

    s_initialized = true;
    ESP_LOGI(TAG, "initialized on GPIO%d", BOARD_WS2812_DIN_GPIO);
    return ESP_OK;
}

esp_err_t ws2812_set_rgb(uint8_t red, uint8_t green, uint8_t blue)
{
    ESP_RETURN_ON_FALSE(s_initialized, ESP_ERR_INVALID_STATE, TAG, "not initialized");

    /* WS2812 expects GRB byte order, MSB first. */
    uint8_t grb[3] = {green, red, blue};

    rmt_transmit_config_t tx_cfg = {
        .loop_count = 0,
        .flags.eot_level = 0,
    };
    ESP_RETURN_ON_ERROR(rmt_transmit(s_chan, s_encoder, grb, sizeof(grb), &tx_cfg),
                        TAG, "rmt_transmit failed");
    ESP_RETURN_ON_ERROR(rmt_tx_wait_all_done(s_chan, pdMS_TO_TICKS(100)),
                        TAG, "rmt_tx_wait_all_done failed");
    vTaskDelay(pdMS_TO_TICKS(WS2812_RESET_US / 1000 + 1));
    return ESP_OK;
}
