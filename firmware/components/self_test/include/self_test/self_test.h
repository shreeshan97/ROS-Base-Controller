#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Start the self-test CLI on USB Serial/JTAG (blocks forever).
 *
 * Commands: help, scan, led, motor, encoder, selftest, stop.
 */
void self_test_start_cli(void);

#ifdef __cplusplus
}
#endif
