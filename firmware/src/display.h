#pragma once

#include <LovyanGFX.hpp>

namespace deskbot {

class Display : public lgfx::LGFX_Device {
  lgfx::Panel_ST7735S panel;
  lgfx::Bus_SPI bus;
  lgfx::Light_PWM backlight;

 public:
  Display() {
    auto busConfig = bus.config();
    busConfig.spi_host = VSPI_HOST;
    busConfig.spi_mode = 0;
    busConfig.freq_write = 27000000;
    busConfig.freq_read = 16000000;
    busConfig.spi_3wire = true;
    busConfig.use_lock = true;
    busConfig.dma_channel = SPI_DMA_CH_AUTO;
    busConfig.pin_sclk = 22; // WeAct SCL
    busConfig.pin_mosi = 21; // WeAct SDA
    busConfig.pin_miso = -1;
    busConfig.pin_dc = 4;
    bus.config(busConfig);
    panel.setBus(&bus);

    auto panelConfig = panel.config();
    panelConfig.pin_cs = 27;
    panelConfig.pin_rst = 19;
    panelConfig.pin_busy = -1;
    panelConfig.panel_width = 128;
    panelConfig.panel_height = 160;
    panelConfig.memory_width = 132;
    panelConfig.memory_height = 162;
    panelConfig.offset_x = 2;
    panelConfig.offset_y = 1;
    panelConfig.offset_rotation = 0;
    panelConfig.readable = false;
    // WeAct's 132x162 controller exposes a 128x160 window at this offset.
    // WeAct panel uses normal color polarity; invert=true made dark pixels white.
    panelConfig.invert = false;
    panelConfig.rgb_order = false;
    panel.config(panelConfig);

    auto lightConfig = backlight.config();
    lightConfig.pin_bl = 14;
    lightConfig.invert = true;
    lightConfig.freq = 44100;
    lightConfig.pwm_channel = 7;
    backlight.config(lightConfig);
    panel.setLight(&backlight);

    setPanel(&panel);
  }
};

} // namespace deskbot
