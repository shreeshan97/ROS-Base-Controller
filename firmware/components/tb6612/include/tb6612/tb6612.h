#pragma once

#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    TB6612_MOTOR_LEFT = 0,
    TB6612_MOTOR_RIGHT = 1,
} tb6612_motor_t;

/**
 * @brief Initialize GPIOs and LEDC PWM channels for both motors.
 */
esp_err_t tb6612_init(void);

/**
 * @brief Set motor speed with sign.
 *
 * @param motor  Motor to drive.
 * @param speed  -255 (full reverse) .. +255 (full forward), 0 = stop.
 */
esp_err_t tb6612_set_speed(tb6612_motor_t motor, int speed);

/**
 * @brief Stop a motor (coast: IN1=IN2=0, PWM=0).
 */
esp_err_t tb6612_stop(tb6612_motor_t motor);

/**
 * @brief Stop both motors.
 */
esp_err_t tb6612_stop_all(void);

#ifdef __cplusplus
}
#endif
