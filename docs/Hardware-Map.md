# Hardware Map

## Power Distribution

The 5V rail is sourced from a **USB-PD trigger board** (not directly from the ESP32-C3's USB-C VBUS). The PD 5V output feeds the motor driver and WS2812 directly, and feeds the ESP32-C3 VB pin through a diode for back-feed protection.

| Rail | Source | Consumers |
| :--- | :--- | :--- |
| **PD 5V** | **USB-PD trigger board** (5V output) | TB6612FNG VM, WS2812 VDD, ESP32-C3 VB (via diode) |
| **3V3** | ESP32-C3 onboard LDO (fed from PD 5V via diode or USB-C) | ESP32-C3, IMU VCC, TB6612FNG VCC, encoder pull-ups |
| **GND** | Common ground | All modules |

> **Power path**: USB-C PD source → PD trigger board (negotiates 5V) → 5V rail → TB6612 VM + WS2812 VDD, and 5V → diode → ESP32-C3 VB pin. The ESP32-C3's own USB-C port remains available for programming/debugging. The series diode on the ESP32 VB feed blocks current from flowing back into the PD rail when USB-C is connected, allowing programming without disconnecting the PD board.

> **Diode note**: Use a Schottky diode (e.g., SS34/1N5819) for a low forward drop (~0.2–0.4V). Verify the voltage at the ESP32-C3's 5V/VB pin stays within the onboard LDO/regulator input requirements (typically ≥4.5V after the drop).

---

## Module 1: ESP32-C3 WeAct Core Board

| Board Pin | Function | Connects To |
| :--- | :--- | :--- |
| 3V3 | Power out | IMU VCC, TB6612 VCC, encoder pull-ups |
| GND | Ground | Common GND bus |
| GPIO0 | Right encoder A | Right motor encoder A |
| GPIO1 | Right encoder B | Right motor encoder B |
| GPIO2 | WS2812 DIN | WS2812 data in |
| GPIO3 | TB6612 PWMB | TB6612 PWMB |
| GPIO4 | TB6612 PWMA | TB6612 PWMA |
| GPIO5 | TB6612 AIN2 | TB6612 AIN2 |
| GPIO6 | TB6612 AIN1 | TB6612 AIN1 |
| GPIO7 | TB6612 BIN1 | TB6612 BIN1 |
| GPIO8 | I2C SDA | IMU SDA |
| GPIO9 | I2C SCL | IMU SCL |
| GPIO10 | TB6612 BIN2 | TB6612 BIN2 |
| GPIO20 | Left encoder B | Left motor encoder B |
| GPIO21 | Left encoder A | Left motor encoder A |
| 5V (VB / VBUS) | Power in | **PD 5V output → diode → VB pin** |
| USB-C | Programming/Debug | Host PC (data only, or power if PD board absent) |

> **Note**: The diode in series with the ESP32 VB feed prevents the PD 5V rail from back-feeding the PC when USB-C is connected for programming. The ESP32's USB-C and the PD-fed VB pin can therefore coexist safely with the diode in place.

---

## Module 2: TB6612FNG H-Bridge

| TB6612 Pin | Function | Connects To |
| :--- | :--- | :--- |
| VM | Motor power | **USB-PD trigger board 5V output** |
| VCC | Logic power | ESP32 3V3 |
| GND | Ground | Common GND |
| STBY | Standby | 3V3 (always enabled) |
| PWMA | Motor A speed | ESP32 GPIO4 |
| AIN1 | Motor A direction | ESP32 GPIO6 |
| AIN2 | Motor A direction | ESP32 GPIO5 |
| AO1 | Motor A output + | Left motor terminal + |
| AO2 | Motor A output − | Left motor terminal − |
| PWMB | Motor B speed | ESP32 GPIO3 |
| BIN1 | Motor B direction | ESP32 GPIO7 |
| BIN2 | Motor B direction | ESP32 GPIO10 |
| BO1 | Motor B output + | Right motor terminal + |
| BO2 | Motor B output − | Right motor terminal − |

> **Note**: With a 5V PD rail, N20 motors will run at 5V nominal. Ensure the PD trigger board's 5V current rating (typically 3A–5A for PD) exceeds the stall current of both N20 motors combined (each N20 stall is roughly 0.5–1.5A depending on gear ratio). If the PD board cannot supply enough current, use a higher PD voltage (e.g., 9V/12V) into a separate buck converter for VM, or a dedicated battery.

---

## Module 3: Left N20 Encoder Motor

| Motor Wire | Connects To |
| :--- | :--- |
| Motor + | TB6612 AO1 |
| Motor − | TB6612 AO2 |
| Encoder VCC | 3V3 |
| Encoder GND | Common GND |
| Encoder A | ESP32 GPIO21 |
| Encoder B | ESP32 GPIO20 |

> Encoder A/B have external pull-up resistors to 3V3.

---

## Module 4: Right N20 Encoder Motor

| Motor Wire | Connects To |
| :--- | :--- |
| Motor + | TB6612 BO1 |
| Motor − | TB6612 BO2 |
| Encoder VCC | 3V3 |
| Encoder GND | Common GND |
| Encoder A | ESP32 GPIO0 |
| Encoder B | ESP32 GPIO1 |

> Encoder A/B have external pull-up resistors to 3V3.

---

## Module 5: WS2812 LED

| WS2812 Pin | Function | Connects To |
| :--- | :--- | :--- |
| VDD | Power | **USB-PD trigger board 5V output** |
| GND | Ground | Common GND |
| DIN | Data in | ESP32 GPIO2 |
| DOUT | Data out | (unconnected, or chain to next LED) |

> GPIO2 is a strapping pin. Add a 10kΩ pull-up to 3V3 on GPIO2 and ensure the WS2812 DIN line does not hold GPIO2 low at power-on.

---

## Module 6: SmartElex 9DoF IMU (ISM330DHCX + MMC5983MA)

| IMU Pin | Function | Connects To |
| :--- | :--- | :--- |
| VCC | Power | ESP32 3V3 |
| GND | Ground | Common GND |
| SDA | I2C data | ESP32 GPIO8 |
| SCL | I2C clock | ESP32 GPIO9 |

> On-board devices: ST **ISM330DHCX** at I2C address **0x6B** (WHO_AM_I
> 0x0F = 0x6B) and Memsic **MMC5983MA** magnetometer at **0x30**
> (product ID 0x2F = 0x30).

> GPIO8/GPIO9 are strapping pins; verify the IMU's I2C pull-ups do not conflict with boot requirements (GPIO8 and GPIO9 must not both be low at power-on).

---

## Module 7: USB-PD Trigger Board

| PD Board Pin | Function | Connects To |
| :--- | :--- | :--- |
| USB-C input | Power input | USB-C PD source (charger/power bank) |
| 5V output + | 5V rail | TB6612 VM, WS2812 VDD, diode anode → ESP32 VB |
| 5V output − (GND) | Ground | Common GND |
| (Optional) CC/SELECT | Voltage select | Set to 5V per board design (jumper or resistor) |

> **Note**: Confirm the trigger board is configured for **5V** output (many default to 9V/12V/20V or require a jumper/resistor selection). Also confirm its 5V current rating is sufficient for motor stall + LED current.

---

## Summary of GPIO Usage

| GPIO | Assignment | Strapping? |
| :--- | :--- | :--- |
| 0 | Right encoder A | No |
| 1 | Right encoder B | No |
| 2 | WS2812 DIN | **Yes** (pull-up recommended) |
| 3 | TB6612 PWMB | No |
| 4 | TB6612 PWMA | No |
| 5 | TB6612 AIN2 | No |
| 6 | TB6612 AIN1 | No |
| 7 | TB6612 BIN1 | No |
| 8 | IMU SDA | **Yes** |
| 9 | IMU SCL | **Yes** (pull-up recommended) |
| 10 | TB6612 BIN2 | No |
| 20 | Left encoder B | No (UART0 RX) |
| 21 | Left encoder A | No (UART0 TX) |

**Reserved/Unused**: GPIO18/19 (USB), GPIO12–17 (Flash), GPIO11 (not broken out).

---

## Wiring Notes

1. **Common ground**: All modules — including the USB-PD trigger board — must share a common GND with the ESP32-C3.
2. **PD board configuration**: Set the trigger board to 5V output; verify with a multimeter before connecting motors.
3. **Power path isolation**: PD 5V → diode → ESP32-C3 VB pin. The diode blocks back-feed from the PD rail into the PC's USB-C VBUS when both are connected, so the PD board and USB-C can be connected simultaneously. Use a Schottky diode and verify the voltage at the ESP32 VB pin after the drop.
4. **Motor current budget**: Check PD trigger board 5V current rating vs. combined N20 stall current; upgrade to a higher PD voltage + buck converter if insufficient.
5. **Encoder pull-ups**: 10kΩ to 3V3 on all four encoder lines if not present on the motor PCB.
6. **Strapping pin safety**: GPIO2, GPIO8, GPIO9 must not be held low at power-on; verify IMU and WS2812 modules.
7. **UART0**: GPIO20/21 used for encoders; use USB Serial/JTAG (GPIO18/19) for logs.
