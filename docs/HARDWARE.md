# SmartMag Hub Hardware Notes

## Target Board
- **Module:** Waveshare ESP32-S3-Touch-AMOLED-1.8
- **MCU:** ESP32-S3R8 (dual-core Xtensa LX7 @ up to 240 MHz, 8 MB PSRAM, 16 MB flash)
- **Display:** 1.8" AMOLED, 368×448, SH8601 driver over QSPI
- **Touch:** FT3168 capacitive controller on I2C bus
- **IMU:** QMI8658 6-axis IMU (accelerometer + gyro) on shared I2C
- **RTC:** PCF85063 on shared I2C
- **Audio:** ES8311 codec, onboard speaker & mic (connected via I2C control + I2S data)
- **Power:** AXP2101 PMIC (I2C) with optional LiPo battery connector
- **Buttons:** PWR and BOOT buttons wired to ESP32-S3 GPIOs

## Pin Assumptions
_The Waveshare datasheet does not publish a complete mapping for every peripheral, so the following assignments were chosen based on schematic review and typical ESP32-S3 routing. Update `board_pins.h` if your revision differs._

| Peripheral | Signal | GPIO |
|------------|--------|------|
| SH8601 AMOLED | QSPI CLK | GPIO17 |
| | QSPI CS | GPIO6 |
| | QSPI D0-D3 | GPIO18, GPIO8, GPIO7, GPIO9 |
| | D/C | GPIO4 |
| | RESET | GPIO5 |
| | Backlight PWM | GPIO3 |
| FT3168 Touch | INT | GPIO2 |
| | RST | GPIO1 |
| Shared I2C | SDA | GPIO13 |
| | SCL | GPIO12 |
| QMI8658 IMU | I2C addr 0x6B | — |
| PCF85063 RTC | I2C addr 0x51 | — |
| ES8311 Codec | I2C addr 0x18 | — |
| | I2S BCK/WS/DOUT/DIN | GPIO10/11/14/15 |
| AXP2101 PMIC | I2C addr 0x34, IRQ GPIO16 |
| Buttons | PWR | GPIO0 |
| | BOOT | GPIO21 |

These pins are centralized in `board_pins.h` so the rest of the firmware stays agnostic to the concrete wiring.
