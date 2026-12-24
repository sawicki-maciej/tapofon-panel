#pragma once
#include "../controls.hpp"
#include <Arduino.h>
#include <Wire.h>
#include <algorithm>
#include <atomic>

namespace board {
// The touch controller CST816D, with the pins and the setting of the Elecrow example. After a
// reset it gets one setting and is then read a hundred times a second. If it stops answering, all
// of this starts again, with a longer and longer pause. The loop never waits for the controller,
// except for a transfer of at most 4 ms.
// The I2C driver of core 3.3.2 has one wait without an end. After a missing acknowledge it waits
// for the stop, and a controller that holds the data line prevents it. So the timer resets the
// controller if a transfer takes too long, and that frees the line.
class Glass final {
  static constexpr int Data = 6, Clock = 7, Reset = 13;
  static constexpr uint8_t Address = 0x15, Fingers = 0x02, StayAwake = 0xfe;
  static constexpr uint32_t ResetMs = 10, StartMs = 120, ReadMs = 10, LongestMs = 300000;
  static constexpr uint32_t StuckMs = 20;
  static constexpr int Misses = 5, Size = 360;
  enum class Step { Reset, Start, Read } step = Step::Reset;
  uint32_t last = 0, wait = ResetMs, pause = ResetMs;
  int missed = 0;
  std::atomic<bool> busy{false};
  std::atomic<uint32_t> started{0};

  void restart() {
    digitalWrite(Reset, LOW);
    step = Step::Reset;
    wait = pause;
    pause = std::min(2 * pause, LongestMs);
  }
  // Runs a transfer under the eye of the guard.
  template <typename Transfer> bool timed(Transfer transfer) {
    started.store(millis());
    busy.store(true);
    const bool done = transfer();
    busy.store(false);
    return done;
  }
  bool send(uint8_t place, int value = -1) {
    Wire.beginTransmission(Address);
    Wire.write(place);
    if (value >= 0)
      Wire.write(static_cast<uint8_t>(value));
    return Wire.endTransmission() == 0;
  }
  bool receive(tapofon::Touch &touch) {
    uint8_t data[5]{};
    if (!send(Fingers) || Wire.requestFrom(Address, sizeof data) != sizeof data)
      return false;
    for (auto &byte : data)
      byte = static_cast<uint8_t>(Wire.read());
    touch.x = (data[1] & 0x0f) << 8 | data[2];
    touch.y = (data[3] & 0x0f) << 8 | data[4];
    // A round screen has no corner. The controller sends it when it has no position. A disturbed
    // transfer ends in ones, and they are no place on the screen either.
    touch.down = data[0] == 1 && (touch.x || touch.y) && touch.x < Size && touch.y < Size;
    return true;
  }

public:
  void begin(uint32_t now) {
    pinMode(Reset, OUTPUT);
    digitalWrite(Reset, LOW);
    Wire.begin(Data, Clock, 400000);
    Wire.setTimeOut(4);
    last = now;
  }
  // Call every millisecond from the timer.
  void guard(uint32_t now) {
    if (busy.load() && now - started.load() >= StuckMs)
      digitalWrite(Reset, LOW);
  }
  // True with a new reading.
  bool read(tapofon::Touch &touch, uint32_t now) {
    if (now - last < wait)
      return false;
    last = now;
    if (step == Step::Reset) {
      digitalWrite(Reset, HIGH);
      step = Step::Start;
      wait = StartMs;
      return false;
    }
    if (step == Step::Start) {
      // Without it the controller falls asleep when no finger is there, and does not answer.
      if (!timed([&] { return send(StayAwake, 0xff); })) {
        restart();
        return false;
      }
      step = Step::Read;
      wait = ReadMs;
      touch = {}; // A contact from before the reset is over.
      return true;
    }
    if (timed([&] { return receive(touch); })) {
      missed = 0;
      pause = ResetMs;
      return true;
    }
    if (++missed < Misses)
      return false;
    missed = 0;
    restart();
    touch = {};
    return true;
  }
};
} // namespace board
