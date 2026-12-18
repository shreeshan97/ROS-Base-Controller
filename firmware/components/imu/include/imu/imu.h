#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize I2C master bus on GPIO8 (SDA) / GPIO9 (SCL).
 */
esp_err_t imu_init(void);

/**
 * @brief Scan the I2C bus, log devices and probe common IMU WHO_AM_I IDs.
 *
 * @return ESP_OK if at least one device responded, ESP_ERR_NOT_FOUND otherwise.
 */
esp_err_t imu_scan(void);

#ifdef __cplusplus
}
#endif
