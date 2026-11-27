# DeskBot dashboard firmware

Direct-mode firmware for ESP32-WROOM/ESP32 DevKit and the WeAct ST7735 128×160 SPI display.

## What it displays

Compact fixed dashboard:

- Clock and date
- Bitcoin price and 24-hour change via CoinGecko
- YouTube subscribers and channel views via YouTube Data API
- Latest uploaded video's likes (`L`); YouTube has no aggregate channel-like counter
- OpenAI organization's current-day cost via `/v1/organization/costs`
- Current weather and humidity via Open-Meteo
- ESP32 Wi-Fi RSSI and free heap

Rows can be enabled/disabled from the device web settings page.

## Wiring

| LCD / touch | ESP32 |
|---|---|
| LCD GND | GND |
| LCD VCC | 3.3V |
| LCD SCL | GPIO22 |
| LCD SDA | GPIO21 |
| LCD RST | GPIO19 |
| LCD DC | GPIO4 |
| LCD CS | GPIO27 |
| LCD BL | GPIO14 |
| TTP223 VCC | 3.3V |
| TTP223 GND | GND |
| TTP223 OUT | GPIO13 |

`SCL` is SPI clock. `SDA` is SPI MOSI; no MISO wire is required.

LCD is physically rotated left 90 degrees; firmware uses `lcd.setRotation(3)`.
Tap TTP223 to cycle compact dashboard, Bitcoin, YouTube, OpenAI, weather, and system pages.

## Build and upload

```bash
cd firmware
pio run
pio run --target upload
pio device monitor
```

If no Wi-Fi is configured, the display shows setup instructions. Connect to the `DeskBot-XXXX` access point with password `deskbot-setup`, then open `http://192.168.4.1/`. After saving, open the device IP shown on the serial monitor for later changes.

## Required setup values

- Wi-Fi SSID and password
- YouTube Data API key and channel ID or `@handle`
- OpenAI Organization Admin API key for the daily-cost row
- Latitude/longitude and POSIX timezone, for example `WIB-7`

The touch button is active-high and debounced in firmware. One tap advances one page; there is no destructive long-press action.

The weather form includes a browser-location helper. HTTP local pages may block browser geolocation; manual coordinates always work.

## Security limits

This requested direct mode stores API keys in ESP32 NVS. A physical attacker with flash access can recover them. HTTPS uses `WiFiClientSecure::setInsecure()` to avoid hard-coding rotating CA certificates; this removes server certificate verification. Use only on a trusted LAN. A companion service with verified TLS is safer for a production deployment.

## Display tuning

`src/display.h` uses `rgb_order = false`. If red and blue are swapped, set it to `true`. The physical left rotation is already configured with `lcd.setRotation(3)`.
