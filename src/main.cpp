#include "board/display.hpp"
#include "board/glass.hpp"
#include "controls.hpp"
#include "light.hpp"
#include <cstdio>
#include <esp_log.h>
#include <hal/usb_serial_jtag_ll.h>

namespace {
using namespace tapofon;
constexpr uint16_t Background = 0x0925, Paper = 0xff39, Accent = 0xfca9, Muted = 0x442f,
                   Detail = 0xa638;
constexpr uint32_t Baud = 115200;
constexpr int TxSize = 256;
constexpr char Brand[] = "T A P O F O N", Waiting[] = "Czekam na Pi", Idle[] = "Przyłóż kartę",
               Playing[] = "GRA", Paused[] = "PAUZA", Volume[] = "Głośność";
board::Screen screen;
board::Glass glass;
Receiver receiver;
Knob knob;
Finger finger(0);
Events events;
Light light(0);
Overlay overlay;
Link usb;
bool blank = true; // Nothing has been drawn since the start of the screen.

// Reuse the bundled ASCII fonts. Anchor the Polish marks to the actual glyph
// bearings and baseline, including the narrow lowercase l and both dotted Zs.
void label(const char *text, int baseline, int limit, uint16_t color, const lgfx::GFXfont &font) {
  Letter run[MaxText]{};
  size_t count = 0;
  int width = 0;
  while (*text && count < MaxText) {
    auto ch = letter(text);
    if (!ch.base)
      break;
    int advance = font.glyph[ch.base - font.first].xAdvance;
    if (width + advance > limit)
      break;
    width += advance;
    run[count++] = ch;
    text += ch.mark == Mark::None ? 1 : 2;
  }
  screen.setFont(&font);
  screen.setTextColor(color);
  int x = 180 - width / 2;
  for (size_t i = 0; i < count; ++i) {
    const auto ch = run[i];
    const auto &g = font.glyph[ch.base - font.first];
    screen.drawChar(static_cast<uint16_t>(ch.base), x, baseline);
    int mid = x + g.xOffset + g.width / 2, top = baseline + g.yOffset;
    switch (ch.mark) {
    case Mark::Acute:
      screen.drawLine(mid - 1, top - 2, mid + 2, top - 5, color);
      screen.drawLine(mid, top - 2, mid + 3, top - 5, color);
      break;
    case Mark::Dot:
      screen.fillCircle(mid, top - 3, 1, color);
      break;
    case Mark::Stroke: {
      int left = x + g.xOffset, y = top + g.height / 2;
      screen.drawLine(left - 2, y + 2, left + 4, y - 2, color);
      screen.drawLine(left - 2, y + 3, left + 4, y - 1, color);
      break;
    }
    case Mark::Tail: {
      int r = x + g.xOffset + g.width - 2;
      screen.drawLine(r, baseline, r - 2, baseline + 3, color);
      screen.drawLine(r - 2, baseline + 3, r + 1, baseline + 4, color);
      screen.drawPixel(r + 2, baseline + 3, color);
      break;
    }
    default:
      break;
    }
    x += g.xAdvance;
  }
}

void icon() {
  // The rounded corners may still show the last cover.
  for (int x : {116, 232})
    for (int y : {46, 162})
      screen.fillRect(x, y, 12, 12, Background);
  screen.fillRoundRect(116, 46, 128, 128, 12, Muted);
  screen.fillRect(162, 89, 5, 45, Paper);
  screen.fillRect(201, 81, 5, 45, Paper);
  for (int i = 0; i < 10; ++i)
    screen.drawLine(162, 82 + i, 205, 74 + i, Paper);
  screen.fillEllipse(154, 133, 13, 9, Paper);
  screen.fillEllipse(193, 125, 13, 9, Paper);
}
void clockText(char (&out)[18], unsigned seconds) {
  if (seconds >= 3600)
    std::snprintf(out, sizeof out, "%u:%02u:%02u", seconds / 3600, seconds / 60 % 60, seconds % 60);
  else
    std::snprintf(out, sizeof out, "%u:%02u", seconds / 60, seconds % 60);
}

void paint(const Snapshot &next, bool showVolume) {
  static Snapshot previous;
  static bool hadCover = false, wasVolume = false;
  bool active = next.active(), hasCover = receiver.cover.image() != nullptr;
  bool reset = blank || active != previous.active() || (!active && next.state != previous.state);
  bool changed = reset || next.state != previous.state;
  bool art = reset || hasCover != hadCover || std::strcmp(next.art, previous.art) != 0;
  bool metadata = reset || std::strcmp(previous.title, next.title) ||
                  std::strcmp(previous.artist, next.artist) ||
                  std::strcmp(previous.album, next.album);
  bool level = reset || showVolume != wasVolume || (showVolume && previous.volume != next.volume);
  bool time = reset || previous.elapsed != next.elapsed || previous.duration != next.duration ||
              previous.track != next.track || previous.count != next.count;
  if (!changed && !art && !metadata && !level && !time)
    return;
  screen.startWrite();
  if (reset)
    screen.fillScreen(Background);
  if (reset || previous.progressAngle() != next.progressAngle()) {
    screen.fillArc(180, 180, 174, 168, 0, 360, Muted);
    if (next.progressAngle())
      screen.fillArc(180, 180, 174, 168, 270, 270 + next.progressAngle(), Accent);
  }
  if (active) {
    if (changed) {
      screen.fillRect(128, 22, 104, 23, Background);
      label(next.state == State::Play ? Playing : Paused, 40, 104, Accent,
            fonts::FreeSansBold9pt7b);
    }
    if (metadata) {
      screen.fillRect(23, 178, 314, 36, Background);
      screen.fillRect(29, 214, 302, 26, Background);
      screen.fillRect(42, 240, 276, 24, Background);
      label(next.title, 205, 302, Paper, fonts::FreeSansBold12pt7b);
      label(next.artist, 232, 288, Accent, fonts::FreeSans9pt7b);
      label(next.album, 256, 266, Detail, fonts::FreeSans9pt7b);
    }
    if (time) {
      char line[48], elapsed[18], duration[18];
      screen.fillRect(65, 264, 230, 25, Background);
      screen.fillRect(81, 289, 198, 23, Background);
      clockText(elapsed, next.elapsed);
      clockText(duration, next.duration);
      if (next.duration) {
        std::snprintf(line, sizeof line, "%s / %s", elapsed, duration);
        label(line, 282, 219, Paper, fonts::FreeSans9pt7b);
      }
      if (next.track && next.count) {
        std::snprintf(line, sizeof line, "%lu / %lu", static_cast<unsigned long>(next.track),
                      static_cast<unsigned long>(next.count));
        label(line, 306, 180, Detail, fonts::FreeSans9pt7b);
      }
    }
  } else if (reset) {
    label(Brand, 81, 218, Accent, fonts::FreeSansBold12pt7b);
  }
  if (art || level) {
    int y = active ? 46 : 116;
    if (showVolume && next.volume >= 0) {
      char number[16];
      std::snprintf(number, sizeof number, "%d%%", next.volume);
      screen.fillRect(active ? 116 : 31, y, active ? 128 : 298, 128, Background);
      label(Volume, y + 32, 126, Detail, fonts::FreeSans9pt7b);
      label(number, y + 80, 126, Paper, fonts::FreeSansBold18pt7b);
      screen.fillRoundRect(124, y + 100, 112, 7, 3, Muted);
      if (next.volume)
        screen.fillRect(124, y + 100, 112 * next.volume / 100, 7, Accent);
    } else if (active) {
      if (hasCover)
        screen.pushImage(116, 46, Side, Side, receiver.cover.image());
      else
        icon();
    } else {
      screen.fillRect(31, 116, 298, 128, Background);
      label(next.state == State::Waiting ? Waiting : Idle, 191, 295, Paper,
            fonts::FreeSansBold18pt7b);
    }
  }
  screen.endWrite();
  previous = next;
  blank = false;
  hadCover = hasCover;
  wasVolume = showVolume;
}
void send(const char *data) {
  auto size = std::strlen(data);
  if (usb.online() && Serial.availableForWrite() >= static_cast<int>(size))
    Serial.write(reinterpret_cast<const uint8_t *>(data), size);
}
// The USB driver can miss the interrupt that starts a transfer. The record then waits until
// something else is sent. Start the transfer again, the way Serial.write() does.
void resume(uint32_t now) {
  static uint32_t idle = 0;
  if (Serial.availableForWrite() == TxSize)
    idle = now;
  if (now - idle < 20)
    return;
  usb_serial_jtag_ll_txfifo_flush();
  usb_serial_jtag_ll_ena_intr_mask(USB_SERIAL_JTAG_INTR_SERIAL_IN_EMPTY);
  idle = now;
}
// Drawing can hold up the loop for longer than a click of a fast turn, and a start of the screen
// for longer than a press. So a timer reads the knob. It also watches the touch controller.
void readKnob() {
  for (const Event event : {knob.rotate(board::channels(), board::Direction),
                            knob.button(digitalRead(board::Button) == LOW, millis())})
    if (event != Event::None)
      events.push(event);
  glass.guard(millis());
}
} // namespace

void setup() {
  Serial.setRxBufferSize(8192);
  Serial.setTxBufferSize(TxSize);
  Serial.begin(Baud);
  Serial.setTxTimeoutMs(1);
  esp_log_level_set("*", ESP_LOG_NONE); // The drivers would write their errors on the wire.
  screen.powerOn();
  screen.setSwapBytes(true);
  paint(receiver.snapshot(millis()), false);
  light = Light(millis());
  glass.begin(millis());
  auto *timer = timerBegin(1000000);
  timerAttachInterrupt(timer, readKnob);
  timerAlarm(timer, 1000, true, 0);
  enableLoopWDT();
}

void loop() {
  static uint32_t hello = 0;
  uint32_t now = millis();
  const auto change = usb.update(bool(Serial), now);
  if (change == Link::Change::Lost) {
    receiver.disconnect();
    // Input is never replayed. Without a connection a flush discards the unsent records, but only
    // up to the end of the ring buffer. The second one clears its beginning.
    Serial.flush();
    Serial.flush();
  }
  for (Event event = events.pop(); event != Event::None; event = events.pop()) {
    const bool press = event == Event::Click;
    const bool own = finger.turn(press, now);
    if (!light.touch(press, now) || !own)
      continue;
    if (!press)
      overlay.turn(now);
    send(encode(event));
  }
  if (Touch touch; glass.read(touch, now)) {
    const Event swipe = finger.move(touch, now);
    const bool used = finger.works(now) || swipe != Event::None;
    if (used && light.touch(false, now) && swipe != Event::None)
      send(encode(swipe));
  }
  // The light knows this press since it came. Told twice, a dark screen would send it.
  if (finger.pressed(now) && light.touch(false, now))
    send(encode(Event::Click));
  for (size_t i = 0; i <= MaxLine && Serial.available(); ++i) {
    int c = Serial.read();
    if (c < 0)
      break;
    receiver.feed(static_cast<char>(c), now);
  }
  const auto &state = receiver.snapshot(now);
  if (usb.online() && !state.rich && (change == Link::Change::Opened || now - hello >= 1000)) {
    send("{\"panel\":2}\n");
    hello = now;
  }
  char request[64];
  if (usb.online() && receiver.cover.request(request, now))
    send(request);
  resume(now);
  // Not during a turn, because the pause of a start would make two turns of it.
  if (light.rests(now))
    blank = screen.revive(now);
  paint(state, overlay.visible(now) && state.volume >= 0);
  // After drawing: a dark screen lights up with the finished picture, and the fade does not jump.
  screen.light(light.update(state.state == State::Play, millis()));
  yield();
}
