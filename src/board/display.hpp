#pragma once
#include <Arduino.h>
#include <LovyanGFX.hpp>

namespace board {
// Elecrow 1.46-inch rotary, software V1.0. See the vendor references in NOTICE.md.
constexpr int EncoderA = 45, EncoderB = 42, Button = 41, Direction = 1;
constexpr int Backlight = 46, Indicator = 40, Rail1 = 1, Rail2 = 2;
constexpr int Clock = 10, Data = 11, Command = 3, Select = 9, Reset = 14;
constexpr int Size = 360;
inline uint8_t channels() { return (digitalRead(EncoderA) << 1) | digitalRead(EncoderB); }

class Screen final : public lgfx::LGFX_Device {
  lgfx::Bus_SPI spi;
  lgfx::Panel_ST77961 panel;

public:
  void powerOn() {
    for (int output : {Rail1, Rail2, Indicator}) {
      pinMode(output, OUTPUT);
      digitalWrite(output, output == Indicator ? LOW : HIGH);
    }
    pinMode(EncoderA, INPUT);
    pinMode(EncoderB, INPUT);
    pinMode(Button, INPUT_PULLUP);
    auto pins = spi.config();
    pins.pin_dc = Command;
    pins.pin_sclk = Clock;
    pins.pin_mosi = Data;
    pins.pin_miso = -1;
    pins.spi_host = SPI2_HOST;
    pins.spi_3wire = true;
    pins.freq_read = 20000000;
    pins.freq_write = 80000000;
    spi.config(pins);
    panel.setBus(&spi);
    auto geometry = panel.config();
    geometry.pin_rst = Reset;
    geometry.pin_cs = Select;
    geometry.panel_width = geometry.memory_width = Size;
    geometry.panel_height = geometry.memory_height = Size;
    geometry.readable = false;
    geometry.rgb_order = true;
    geometry.invert = false;
    panel.config(geometry);
    setPanel(&panel);
    init();
    ledcAttach(Backlight, 5000, 8);
    ledcWrite(Backlight, 155);
  }
};
} // namespace board
