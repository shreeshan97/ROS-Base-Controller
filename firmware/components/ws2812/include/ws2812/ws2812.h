#pragma once

#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize WS2812 RMT driver on GPIO2.
 */
esp_err_t ws2812_init(void);

/**
 * @brief Set LED color (0..255 per channel).
 */
esp_err_t ws2812_set_rgb(uint8_t red, uint8_t green, uint8_t blue);

#ifdef __cplusplus
}
#endif
