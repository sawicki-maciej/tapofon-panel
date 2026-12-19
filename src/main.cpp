#include "board/display.hpp"
#include "controls.hpp"
#include <cstdio>

namespace {
using namespace tapofon;
constexpr uint16_t Background = 0x0925, Paper = 0xff39, Accent = 0xfca9, Muted = 0x442f;
constexpr const char *Brand = "T A P O F O N";
constexpr uint32_t Baud = 115200;
const char *headline(State state) {
  switch (state) {
  case State::Play:
    return "GRA";
  case State::Pause:
    return "PAUZA";
  case State::Stop:
    return "Przyloz karte";
  default:
    return "Czekam na Pi";
  }
}
board::Screen screen;
Receiver receiver;
Knob knob(0);
void paint(const Snapshot &next) {
  static Snapshot previous;
  static bool first = true;
  const bool stateChanged = first || previous.state != next.state;
  const bool titleChanged = stateChanged || std::strcmp(previous.title, next.title) != 0;
  const bool volumeChanged = first || previous.volume != next.volume;
  if (!titleChanged && !volumeChanged)
    return;
  screen.startWrite();
  if (first) {
    screen.fillScreen(Background);
    screen.drawCircle(180, 180, 166, Muted);
    screen.setTextDatum(middle_center);
    screen.setTextColor(Accent, Background);
    screen.setFont(&fonts::FreeSansBold12pt7b);
    screen.drawString(Brand, 180, 64);
    first = false;
  }
  screen.setTextColor(Paper, Background);
  if (stateChanged) {
    screen.fillRect(40, 103, 280, 56, Background);
    screen.setFont(&fonts::FreeSansBold18pt7b);
    screen.drawString(headline(next.state), 180, 131);
  }
  if (titleChanged) {
    screen.fillRect(24, 166, 312, 48, Background);
    if (next.state == State::Play || next.state == State::Pause) {
      screen.setFont(&fonts::FreeSans12pt7b);
      auto clipped = next;
      size_t count = std::strlen(clipped.title);
      while (count && screen.textWidth(clipped.title) > 303)
        clipped.title[--count] = 0;
      screen.drawString(clipped.title, 180, 191);
    }
  }
  if (volumeChanged) {
    screen.fillRect(80, 218, 200, 75, Background);
    if (next.volume >= 0) {
      screen.setFont(&fonts::FreeSansBold18pt7b);
      char label[16];
      std::snprintf(label, sizeof label, "%d%%", next.volume);
      screen.drawString(label, 180, 247);
      screen.fillRoundRect(80, 282, 200, 8, 4, Muted);
      if (next.volume)
        screen.fillRect(80, 282, next.volume * 2, 8, Accent);
    }
  }
  screen.endWrite();
  previous = next;
}
void sendEvent(Event event) {
  if (event == Event::None || !Serial)
    return;
  const char *data = encode(event);
  const auto size = std::strlen(data);
  if (Serial.availableForWrite() >= static_cast<int>(size))
    Serial.write(reinterpret_cast<const uint8_t *>(data), size);
}
} // namespace
void setup() {
  Serial.setRxBufferSize(1024);
  Serial.begin(Baud);
  Serial.setTxTimeoutMs(1);
  screen.powerOn();
  knob = Knob(board::channels());
  paint(receiver.snapshot(millis()));
  enableLoopWDT();
}
void loop() {
  static bool connected = false;
  if (!Serial && connected)
    receiver.disconnect();
  connected = bool(Serial);
  sendEvent(knob.rotate(board::channels(), board::Direction));
  sendEvent(knob.button(digitalRead(board::Button) == LOW, millis()));
  for (size_t i = 0; i <= MaxLine && Serial.available(); ++i) {
    int c = Serial.read();
    if (c < 0)
      break;
    receiver.feed(static_cast<char>(c), millis());
  }
  paint(receiver.snapshot(millis()));
  yield();
}
