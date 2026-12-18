#include "imu/imu.h"

#include <stdio.h>
#include "board/pins.h"
#include "driver/i2c_master.h"
#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "imu";

#define IMU_I2C_PORT         I2C_NUM_0
#define IMU_I2C_SPEED_HZ     100000
#define IMU_PROBE_TIMEOUT_MS 50

static i2c_master_bus_handle_t s_bus = NULL;
static bool s_initialized = false;

esp_err_t imu_init(void)
{
    if (s_initialized) {
        return ESP_OK;
    }

    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = IMU_I2C_PORT,
        .sda_io_num = BOARD_IMU_SDA_GPIO,
        .scl_io_num = BOARD_IMU_SCL_GPIO,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus_cfg, &s_bus), TAG,
                        "i2c_new_master_bus failed");

    s_initialized = true;
    ESP_LOGI(TAG, "I2C bus ready (SDA=GPIO%d, SCL=GPIO%d, %d Hz)",
             BOARD_IMU_SDA_GPIO, BOARD_IMU_SCL_GPIO, IMU_I2C_SPEED_HZ);
    return ESP_OK;
}

static esp_err_t read_reg(uint8_t addr, uint8_t reg, uint8_t *val)
{
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = IMU_I2C_SPEED_HZ,
    };
    i2c_master_dev_handle_t dev = NULL;
    esp_err_t err = i2c_master_bus_add_device(s_bus, &dev_cfg, &dev);
    if (err != ESP_OK) {
        return err;
    }
    err = i2c_master_transmit_receive(dev, &reg, 1, val, 1, IMU_PROBE_TIMEOUT_MS);
    i2c_master_bus_rm_device(dev);
    return err;
}

/* Identify known sensors on the bus. Returns a short sensor name or NULL. */
static const char *identify_sensor(uint8_t addr, uint8_t *id_out)
{
    uint8_t val = 0;

    /* SmartElex 9DoF IMU Breakout: ST ISM330DHCX (0x6A/0x6B). */
    if (addr == 0x6A || addr == 0x6B) {
        if (read_reg(addr, 0x0F, &val) == ESP_OK) {
            *id_out = val;
            if (val == 0x6B) {
                return "ISM330DHCX";
            }
        }
    }

    /* SmartElex 9DoF IMU Breakout: Memsic MMC5983MA magnetometer (0x30).
     * Product ID register 0x2F, expected 0x30. */
    if (addr == 0x30) {
        if (read_reg(addr, 0x2F, &val) == ESP_OK) {
            *id_out = val;
            if (val == 0x30) {
                return "MMC5983MA";
            }
        }
    }

    if (addr == 0x68 || addr == 0x69) {
        /* MPU6050 / MPU6500 / MPU9250 family: WHO_AM_I at 0x75. */
        if (read_reg(addr, 0x75, &val) == ESP_OK) {
            *id_out = val;
            switch (val) {
            case 0x68: return "MPU6050";
            case 0x70: return "MPU6500";
            case 0x71: return "MPU9250";
            case 0x73: return "MPU6555";
            default: break;
            }
        }
        /* ICM-20948: WHO_AM_I at 0x00 = 0xEA. */
        if (read_reg(addr, 0x00, &val) == ESP_OK && val == 0xEA) {
            *id_out = val;
            return "ICM-20948";
        }
        /* BMI160: CHIP_ID at 0xD0 = 0xD1. */
        if (read_reg(addr, 0xD0, &val) == ESP_OK && val == 0xD1) {
            *id_out = val;
            return "BMI160";
        }
    }

    *id_out = val;
    return NULL;
}

esp_err_t imu_scan(void)
{
    ESP_RETURN_ON_FALSE(s_initialized, ESP_ERR_INVALID_STATE, TAG, "not initialized");

    int found = 0;
    for (uint8_t addr = 0x08; addr <= 0x77; addr++) {
        if (i2c_master_probe(s_bus, addr, IMU_PROBE_TIMEOUT_MS) != ESP_OK) {
            continue;
        }
        found++;
        uint8_t id = 0;
        const char *name = identify_sensor(addr, &id);
        printf("  I2C device found at 0x%02X", addr);
        if (name != NULL) {
            printf(" - %s (ID=0x%02X)", name, id);
        } else {
            printf(" - unknown (ID=0x%02X)", id);
        }
        printf("\n");
    }

    if (found == 0) {
        printf("  no I2C devices found on SDA=GPIO%d / SCL=GPIO%d\n",
               BOARD_IMU_SDA_GPIO, BOARD_IMU_SCL_GPIO);
        return ESP_ERR_NOT_FOUND;
    }
    return ESP_OK;
}
