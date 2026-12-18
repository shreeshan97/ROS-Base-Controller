# Firmware

ESP-IDF (v5+/v6) project for the ESP32-C3 base controller. Currently provides
a serial self-test CLI for motors, encoders, IMU, and WS2812; the future
micro-ROS node will live under `components/ros_node/`.

## Build & flash

```sh
. ~/esp/esp-idf/export.sh
cd firmware
idf.py set-target esp32c3
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

Console is routed to the ESP32-C3 USB Serial/JTAG port (GPIO18/19), keeping
GPIO20/21 free for the left encoder. GPIO0/1 are used for the right encoder.

## Self-test commands

Type a command followed by Enter in `idf.py monitor`:

| Command | Action |
| :--- | :--- |
| `help` | Show commands |
| `scan` | Scan I2C bus and identify IMU (ISM330DHCX 0x6B, MMC5983MA 0x30) |
| `led` | Cycle WS2812 R/G/B/W/off |
| `motor` | Drive each motor forward/reverse and report encoder direction/RPM |
| `rpm` | Full-speed (PWM=255) RPM check for both motors |
| `encoder` | Passive encoder count/RPM reading for 2 s |
| `cal` | 20 s live count window to hand-turn each wheel 1 rev (CPR check) |
| `selftest` | Run IMU, LED, and motor tests with summary |
| `stop` | Stop both motors |

Lift the robot so wheels spin freely before running `motor` or `selftest`.

Encoder RPM assumes 11 PPR x 4 quadrature = 44 counts per motor-shaft rev
x 100:1 gearbox = 4400 counts/output rev (`BOARD_ENCODER_PPR`,
`BOARD_ENCODER_GEAR_RATIO` in `components/board/include/board/pins.h`).
Adjust if your N20 variant differs.

## Layout

```
firmware/
├── CMakeLists.txt
├── sdkconfig.defaults
├── main/                  entry point
└── components/
    ├── board/             pin map and encoder/motor constants
    ├── tb6612/            dual H-bridge motor driver
    ├── encoder/           GPIO-interrupt quadrature decoder
    ├── ws2812/            RMT WS2812 driver
    ├── imu/               I2C bus scan / WHO_AM_I probe
    ├── self_test/         self-test routines + serial CLI
    └── ros_node/          reserved for future micro-ROS node
```
