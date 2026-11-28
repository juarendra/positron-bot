# Changelog

## Unreleased
- Added production DeskBot pages and integrations in `firmware/src/main.cpp`: configurable page order, Pomodoro timer, desk-pet animation, remote PC/AI/room/home/music data, notifications, serial Wi-Fi provisioning, and ArduinoOTA.
- Added `firmware/partitions.csv`, OTA PlatformIO environment, settings controls in `firmware/src/web_page.h`, and setup/bridge/OTA documentation in `firmware/README.md`.
- Added standard-library PC telemetry bridge at `tools/deskbot_bridge.py`.
- Evidence: `pio run` succeeded at 1,310,447 / 1,572,864 bytes (83.3% flash) and 58,048 / 327,680 bytes (17.7% RAM); USB upload to COM7 succeeded with hash verification; OTA upload to `192.168.1.4` succeeded; `/api/status`, bridge `--once`, and `/api/notify` smoke checks returned successfully.
- Impact: first update with the custom partition table requires USB; later firmware updates can use `esp32dev-ota` over LAN. Rollback requires restoring the previous partition configuration and USB flashing.
- Refined the idle robot-eye screensaver in `firmware/src/main.cpp`: 24-frame Cozmo/RoboEyes-inspired gaze cycle with blink, curious, sleepy poses, pupil highlights, cyan/green/blue mood colors, and partial eye-region redraws at 140 ms to avoid full-screen flicker.
- Bumped firmware version to `0.3.1`.
- Research references: FluxGarage RoboEyes (smooth transitions, moods, blink/idle), playfultechnology/esp32-eyes (dynamic Cozmo-style expressions), and desk-buddy social/video builds with touch and emotion reactions. No new dependency or hardware required.
- Added selectable screensaver modes in `firmware/src/main.cpp` and `firmware/src/web_page.h`: digital clock is now the default; robot-eye animation remains available. Clock redraws only its content area once per second.
- Bumped firmware version to `0.3.3`.
- Evidence: both PlatformIO environments built `SUCCESS` at 1,315,927 / 1,572,864 bytes (83.7% flash) and 58,056 / 327,680 bytes (17.7% RAM); OTA upload to `192.168.1.4` returned `SUCCESS`; `/api/status` returned firmware `0.3.3` with `screensaver_mode:"clock"`; settings page had zero unresolved placeholders and both mode options.
- Added `lcd-tester/` standalone ST7735 color and text test firmware for the supplied ESP32 pin mapping.
- Replaced the LCD tester's LovyanGFX path with an Adafruit ST7735S software-SPI diagnostic and static active-low backlight to isolate driver/GPIO issues after the power-path hypothesis was disproven.
- Changed diagnostic to a static white text screen after the user reported the intentional black test frame as a possible failure.
- Flipped diagnostic backlight test from static LOW to static HIGH after the user reported the panel remained off.
- Returned diagnostic to static LOW backlight and switched initializer to `INITR_BLACKTAB` based on the exact WeAct panel variant notes; uploaded to COM7 for the next observation.
- Corrected wiring to the user's final mapping: `CS=GPIO27`, `BL=GPIO14`, `DC=GPIO4`; previous tester/firmware mapping had CS and BL swapped.
- Corrected WeAct controller window offsets (`132x162` memory, visible `128x160` at `(2,1)`) and inverted backlight control after user reported a blinking blank panel.
- Added `firmware/` direct-mode DeskBot dashboard with Wi-Fi setup AP, NVS configuration, web settings, CoinGecko Bitcoin data, YouTube channel/latest-video statistics, OpenAI daily cost, Open-Meteo weather, clock, and ESP32 health.
- Added production support for left-rotated landscape LCD (`setRotation(3)`) and TTP223 active-high tap navigation on GPIO13.
- Removed one-second full-screen redraws; dashboard now redraws only on minute changes, data refresh, page taps, or state changes. Shortened detail-page touch hint to `TAP NEXT` to prevent clipping.
- Evidence: LCD tester PlatformIO build and dashboard firmware PlatformIO build both completed with `SUCCESS`; dashboard uses 1,229,283 bytes / 93.8% of the default 1,310,720-byte app partition and 53,180 bytes / 16.2% RAM.
- Impact: direct mode stores API keys on the ESP32 and currently uses insecure TLS verification; rollback is deleting `firmware/` and `lcd-tester/`.
