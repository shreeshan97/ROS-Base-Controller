#pragma once

#include "driver/gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Pin map: see docs/Hardware-Map.md */

/* Encoders */
#define BOARD_LEFT_ENC_A_GPIO   GPIO_NUM_21
#define BOARD_LEFT_ENC_B_GPIO   GPIO_NUM_20
#define BOARD_RIGHT_ENC_A_GPIO  GPIO_NUM_0
#define BOARD_RIGHT_ENC_B_GPIO  GPIO_NUM_1

/* WS2812 */
#define BOARD_WS2812_DIN_GPIO   GPIO_NUM_2

/* TB6612FNG motor driver (STBY tied to 3V3) */
#define BOARD_MOTOR_A_PWM_GPIO  GPIO_NUM_4   /* PWMA -> left motor */
#define BOARD_MOTOR_A_IN1_GPIO  GPIO_NUM_6   /* AIN1 */
#define BOARD_MOTOR_A_IN2_GPIO  GPIO_NUM_5   /* AIN2 */
#define BOARD_MOTOR_B_PWM_GPIO  GPIO_NUM_3   /* PWMB -> right motor */
#define BOARD_MOTOR_B_IN1_GPIO  GPIO_NUM_7   /* BIN1 */
#define BOARD_MOTOR_B_IN2_GPIO  GPIO_NUM_10  /* BIN2 */

/* IMU I2C (strapping pins: do not hold low at power-on) */
#define BOARD_IMU_SDA_GPIO      GPIO_NUM_8
#define BOARD_IMU_SCL_GPIO      GPIO_NUM_9

/* Encoder geometry / motor spec.
 * N20 magnetic Hall encoder on these motors: 11 PPR per channel on the motor
 * shaft, x4 quadrature decoding = 44 counts per motor-shaft revolution.
 * N20 100 RPM gearmotor uses a 1:100 gearbox:
 * 44 * 100 = 4400 counts per output-shaft revolution.
 * Verified against motor speed: at PWM=255 (5V) RPM ~85, PWM=150 ~47
 * (6V 100 RPM motor running at 5V, linear with duty). */
#define BOARD_ENCODER_PPR                   11.0f
#define BOARD_ENCODER_COUNTS_PER_SHAFT_REV  (BOARD_ENCODER_PPR * 4.0f)
#define BOARD_ENCODER_GEAR_RATIO            100.0f
#define BOARD_ENCODER_COUNTS_PER_OUTPUT_REV \
    (BOARD_ENCODER_COUNTS_PER_SHAFT_REV * BOARD_ENCODER_GEAR_RATIO)
#define BOARD_MOTOR_NOMINAL_RPM             100.0f

/* Direction sign so motor forward (tb6612_set_speed > 0) yields positive counts. */
#define BOARD_ENCODER_LEFT_SIGN             (-1)
#define BOARD_ENCODER_RIGHT_SIGN            (-1)

#ifdef __cplusplus
}
#endif
