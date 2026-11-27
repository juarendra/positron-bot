# WeAct ST7735 LCD tester

Standalone PlatformIO test firmware for the WeAct ST7735 1.8-inch 128×160 SPI module and ESP32-WROOM/ESP32 DevKit.

## Wiring

| LCD | ESP32 |
|---|---|
| GND | GND |
| VCC | 3.3V |
| SCL | GPIO22 |
| SDA | GPIO21 |
| RST | GPIO19 |
| DC | GPIO4 |
| CS | GPIO27 |
| BL | GPIO14 |

`SCL` is SPI clock and `SDA` is SPI MOSI. The display does not need MISO for this test.

## Run

From this directory:

```bash
pio run
pio run --target upload
pio device monitor
```

The diagnostic now holds a static white text screen after initialization; it does not intentionally switch to a black frame.

## If the screen is wrong

- This diagnostic uses Adafruit's `INITR_BLACKTAB` ST7735S initializer and software SPI on the exact assigned pins.
- Backlight is static LOW and initializer is `INITR_BLACKTAB` for the WeAct panel variant; no PWM is involved.
- Static white screen with text is expected. If it stays dark, verify VCC is 3.3V, common GND, and `CS=GPIO27/DC=GPIO4/RST=GPIO19` wiring. FT231X should provide UART TX/RX/GND only, not ESP32 power.
- If this diagnostic works, the earlier driver configuration was the problem. If it remains blank, the fault is wiring, panel variant, or the LCD module.
- Do not feed 5V into ESP32 GPIO pins. The chosen LCD VCC is 3.3V.
