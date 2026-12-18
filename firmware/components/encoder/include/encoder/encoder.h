#pragma once

#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    ENCODER_LEFT = 0,
    ENCODER_RIGHT = 1,
} encoder_id_t;

/**
 * @brief Install GPIO interrupts for both quadrature encoders.
 */
esp_err_t encoder_init(void);

/**
 * @brief Return signed accumulated quadrature count.
 *
 * Positive counts correspond to forward rotation (A leading B) as wired.
 */
int32_t encoder_get_count(encoder_id_t id);

/**
 * @brief Reset accumulated count to zero.
 */
void encoder_reset(encoder_id_t id);

/**
 * @brief Debug: number of ISR invocations since last reset.
 */
uint32_t encoder_get_isr_calls(encoder_id_t id);

#ifdef __cplusplus
}
#endif
