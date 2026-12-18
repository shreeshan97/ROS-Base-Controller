idf_component_register(
    SRCS "self_test.c"
    INCLUDE_DIRS "include"
    REQUIRES board tb6612 encoder ws2812 imu esp_driver_usb_serial_jtag esp_timer
)
