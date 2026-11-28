# Подключение PEPEW Clock

Плата **ESP32-S3 N16R8**, дисплей **ILI9341 TFT 2.8″ / 320×240**, SPI.

| ILI9341 | ESP32-S3 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| CS | GPIO10 |
| RST | GPIO11 |
| DC | GPIO12 |
| MOSI / SDA | GPIO13 |
| SCK / CLK | GPIO14 |
| LED | 3V3, только если модуль рассчитан на такое подключение |
| MISO / SDO | Не используется |

Подключение проверено в версии v1.4.6 на конкретном модуле. Прежде чем подключать другой модуль, сверяйте его спецификацию питания и подсветки.

Настройки Arduino IDE:
- ESP32S3 Dev Module
- Flash Size: 16 MB
- PSRAM: OPI PSRAM
- CPU: 240 MHz
- Core ESP32: 3.3.13
- Libraries: Adafruit GFX Library; Adafruit ILI9341; Adafruit BusIO

Первичная прошивка через USB-C COM/UART. Изменение **Partition Scheme** для OTA проводится только после резервного копирования.
