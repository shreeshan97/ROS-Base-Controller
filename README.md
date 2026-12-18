# ROS-Base-Controller

ESP32-C3 based ROS 2 base controller node with a dual N20 motor driver, quadrature encoders, a 9DoF IMU, and a WS2812 status LED. Power is supplied by a USB-PD trigger board.

## Hardware

- **MCU**: ESP32-C3 WeAct Core Board (USB Serial/JTAG for flashing and logs)
- **Motor driver**: TB6612FNG dual H-bridge
- **Motors**: 2x N20 gear motors with quadrature encoders
- **IMU**: SmartElex 9DoF IMU over I2C
- **LED**: WS2812 addressable RGB LED
- **Power**: USB-PD trigger board at 5V (motor driver + LED direct; ESP32 VB via series Schottky diode)

See [`docs/Hardware-Map.md`](docs/Hardware-Map.md) for the full pinout, power distribution, and wiring notes.

## Repository Layout

- `docs/` — hardware documentation
- `firmware/` — ESP-IDF firmware (self-test CLI; micro-ROS node planned)
- `hardware/` — board schematics / PCB files
