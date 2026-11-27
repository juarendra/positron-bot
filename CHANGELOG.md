# Changelog

## Unreleased

- Added `lcd-tester/` standalone ST7735 color and text test firmware for the supplied ESP32 pin mapping.
- Replaced the LCD tester's LovyanGFX path with an Adafruit ST7735S software-SPI diagnostic and static active-low backlight to isolate driver/GPIO issues after the power-path hypothesis was disproven.
- Changed diagnostic to a static white text screen after the user reported the intentional black test frame as a possible failure.
- Flipped diagnostic backlight test from static LOW to static HIGH after the user reported the panel remained off.
- Returned diagnostic to static LOW backlight and switched initializer to `INITR_BLACKTAB` based on the exact WeAct panel variant notes; uploaded to COM7 for the next observation.
- Corrected wiring to the user's final mapping: `CS=GPIO27`, `BL=GPIO14`, `DC=GPIO4`; previous tester/firmware mapping had CS and BL swapped.
- Corrected WeAct controller window offsets (`132x162` memory, visible `128x160` at `(2,1)`) and inverted backlight control after user reported a blinking blank panel.
- Added `firmware/` direct-mode DeskBot dashboard with Wi-Fi setup AP, NVS configuration, web settings, CoinGecko Bitcoin data, YouTube channel/latest-video statistics, OpenAI daily cost, Open-Meteo weather, clock, and ESP32 health.
- Added production support for left-rotated landscape LCD (`setRotation(3)`) and TTP223 active-high tap navigation on GPIO13.
- Evidence: LCD tester PlatformIO build and dashboard firmware PlatformIO build both completed with `SUCCESS`; dashboard uses 1,229,283 bytes / 93.8% of the default 1,310,720-byte app partition and 53,180 bytes / 16.2% RAM.
- Impact: direct mode stores API keys on the ESP32 and currently uses insecure TLS verification; rollback is deleting `firmware/` and `lcd-tester/`.
