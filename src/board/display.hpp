#pragma once
#include <Arduino.h>
#include <LovyanGFX.hpp>

namespace board {
// Elecrow 1.46-inch rotary, software V1.0. See the vendor references in NOTICE.md.
constexpr int EncoderA = 45, EncoderB = 42, Button = 41, Direction = 1;
constexpr int Backlight = 46, Indicator = 40, Rail1 = 1, Rail2 = 2;
constexpr uint32_t FullDuty = 2480; // of 4096
constexpr int Clock = 10, Data = 11, Command = 3, Select = 9, Reset = 14;
constexpr int Size = 360;
inline uint8_t channels() { return (digitalRead(EncoderA) << 1) | digitalRead(EncoderB); }

// After a power cut the controller can lose the beginning of the first transmission. The library
// sends the whole start-up list in it, so the commands arrive shifted or not at all. The screen
// stays black, or it lights up without some of its settings. No-operations in a transmission of
// their own take the loss.
struct Controller final : lgfx::Panel_ST77961 {
  bool init(bool reset) override {
    if (!lgfx::Panel_Device::init(reset))
      return false;
    startWrite();
    writeCommand(0, 1);
    endWrite();
    return lgfx::Panel_ST77961::init(false);
  }
  // The status after the start-up list: awake, on, 16-bit colour. It finds a screen that stayed
  // asleep, not a missing setting. The exact word was read on one board.
  bool ready() { return readCommand(0x09, 0, 4) == 0x00065380; }
};

class Screen final : public lgfx::LGFX_Device {
  lgfx::Bus_SPI spi;
  Controller panel;
  uint32_t duty = 0;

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
    for (int i = 0; i < 5; ++i) {
      init();
      if (panel.ready())
        break;
    }
    ledcAttach(Backlight, 5000, 12);
  }
  // From 0 to 1. The green power LED goes out together with the screen.
  void light(float share) {
    const auto next = static_cast<uint32_t>(share * FullDuty + 0.5f);
    if (next == duty)
      return;
    duty = next;
    ledcWrite(Backlight, duty);
    digitalWrite(Indicator, duty ? LOW : HIGH);
  }
};
} // namespace board
