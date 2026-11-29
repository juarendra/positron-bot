# DeskBot dashboard firmware

Direct-mode firmware for ESP32-WROOM/ESP32 DevKit and the WeAct ST7735 128×160 SPI display.

## Features

Home and detail pages:

- Clock, date, Wi-Fi signal, free heap, and uptime
- Bitcoin price and 24-hour change via CoinGecko
- YouTube subscribers, channel views, and latest-video likes via YouTube Data API
- OpenAI organization's current-day cost via `/v1/organization/costs`
- Current weather and humidity via Open-Meteo
- Local Pomodoro timer with configurable work/break durations
- Desk-pet face animation and idle robot-eye screensaver
- Optional PC, AI-agent, room, smart-home, music, task, and notification data through `/api/telemetry`

Pages can be enabled, disabled, and reordered from the device settings page. TTP223 short tap advances pages. Hold on the Focus page starts or stops the Pomodoro timer.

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
Tap TTP223 to cycle configured pages. Page codes: `0` home, `1` BTC, `2` YouTube, `3` OpenAI, `4` weather, `5` system, `6` focus, `7` desk pet, `8` remote, `9` notice. After the configured idle timeout, the LCD shows the selected screensaver; touch wakes it back to Home.
Screensaver defaults to a digital clock with large HH:MM, seconds, date, and partial updates each second. The screensaver also shows laptop CPU, RAM, and average GPU usage when bridge telemetry is available. When Digital clock is selected, `Clock style` offers Modern large digits, Seven-segment LED, Terminal/system, and Split-flap retro. Settings can also switch to the Dasai Mochi face gallery with 24 expressions, or `Mochi faces + time/date`, which places HH:MM and laptop CPU/RAM/GPU status below the animated face. Screensavers no longer show `TAP TO WAKE`. Set idle timeout to `0` to disable screensaver.
Bitcoin price uses CoinGecko's free public endpoint without an API key. For USD, firmware falls back to Binance public market data if CoinGecko fails. `/api/status` reports BTC and YouTube validity, counts, errors, `screensaver_mode`, `clock_style`, `theme`, laptop CPU/RAM/GPU telemetry, and `last_error` for diagnosis. YouTube requests use the official `youtube.googleapis.com` host and HTTP/1.0 to avoid chunked-response parser failures on ESP32. The web UI has a standalone **Restart device** button; saving settings also restarts the device.

## Build and upload

```bash
cd firmware
pio run
pio run --target upload
pio device monitor
```
`partitions.csv` reserves two 1.5 MB OTA application slots; the first flash after this change must be done over USB.

If no Wi-Fi is configured, the display shows setup instructions. Connect to the `DeskBot-XXXX` access point with password `deskbot-setup`, then open `http://192.168.4.1/`. After Wi-Fi setup, use `http://deskbot-display.local/` for the web UI; the DHCP IP may change after restart. The current IP is also shown on the serial monitor and `/api/status`.
USB recovery provisioning: open the serial port at `115200` and send `WIFI <ssid> <password>`. The firmware saves both values to NVS and restarts. Do not paste credentials into source files or commit history.
## Network OTA

The firmware starts ArduinoOTA after Wi-Fi connects and advertises `deskbot-display.local`.

```bash
cd firmware
pio run -e esp32dev-ota -t upload --upload-port deskbot-display.local
```

Use the device IP instead of the mDNS name if Windows cannot resolve `.local`. Configure an OTA password in the settings page before using OTA on a shared network. Keep one USB recovery path available.
Web UI OTA is available under `firmware OTA` on the settings page. Upload matching `.bin` firmware; if an OTA password is configured, enter it in the upload form. The device validates the image, writes the inactive OTA slot, and restarts only after validation succeeds.

## Optional companion bridge

`tools/deskbot_bridge.py` sends PC telemetry to the ESP32 using only Python's standard library. On Windows it reports CPU, RAM, and the average `engtype_3D` GPU engine usage; on Linux it uses `nvidia-smi` when available. The main dashboard adds a compact `PC` row; the remote detail page keeps the complete PC/AI/room view.

```bash
python tools/deskbot_bridge.py --device http://<device-ip> --token <bridge-token> --interval 10
```

Optional `--extra-json` data is merged into the request. Example:

```json
{
  "ai": {"status": "RUNNING", "used": 42, "limit": 100},
  "room": {"temperature": 25.4, "humidity": 61, "aqi": 18},
  "home": {"status": "DESK LIGHT ON"},
  "music": {"title": "Focus Mix", "artist": "DeskBot"},
  "task": {"text": "Ship firmware"},
  "notification": {"title": "BUILD", "message": "Upload complete", "ttl": 30}
}
```

POST the same JSON to `/api/notify` for a notification-only update. Configure a bridge token to require `X-DeskBot-Token`.


## Required setup values

- Wi-Fi SSID and password
- YouTube Data API key and channel ID or `@handle`
- OpenAI Organization Admin API key for the daily-cost row
- Latitude/longitude and POSIX timezone, for example `WIB-7`

The touch button is active-high and debounced in firmware. One tap advances one page. Hold on the Focus page starts or stops the Pomodoro timer.

The weather form includes a browser-location helper. HTTP local pages may block browser geolocation; manual coordinates always work.

## Security limits

This direct mode stores API keys in ESP32 NVS. A physical attacker with flash access can recover them. HTTPS uses `WiFiClientSecure::setInsecure()` and OTA is unauthenticated unless an OTA password is configured. Use only on a trusted LAN. A companion service with verified TLS is safer for production.

## Display tuning

`src/display.h` uses `rgb_order = false`. If red and blue are swapped, set it to `true`. The physical left rotation is already configured with `lcd.setRotation(3)`.
