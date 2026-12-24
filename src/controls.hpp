#pragma once
#include "protocol.hpp"
#include <atomic>

namespace tapofon {
// Clicks and presses on their way from the timer interrupt to the loop, in their order.
class Events {
  static constexpr uint32_t Size = 64; // A power of two, so the counters may wrap.
  Event events[Size]{};
  std::atomic<uint32_t> in{0}, out{0};

public:
  // Runs in the interrupt. An event that finds no room is lost.
  void push(Event event) {
    const uint32_t at = in.load();
    if (at - out.load() == Size)
      return;
    events[at % Size] = event;
    in.store(at + 1);
  }
  Event pop() {
    const uint32_t at = out.load();
    if (at == in.load())
      return Event::None;
    const Event event = events[at % Size];
    out.store(at + 1);
    return event;
  }
};

class Knob {
  // The ring rests with both contacts open or with both closed. One click leads from one to the
  // other, and in between only one contact is closed.
  static constexpr uint8_t Closed = 0, Open = 3, Unknown = 4;
  uint8_t rest = Unknown, between = Unknown;
  bool forward = true;
  bool raw = false, pressed = false;
  uint32_t edge = 0;

public:
  // A timer interrupt calls both.
  Event rotate(uint8_t ab, int direction) {
    if (ab != Closed && ab != Open) {
      between = ab;
      return Event::None;
    }
    const bool click = ab != rest && rest != Unknown;
    // The contact that closes first or opens last tells the direction. If the state in between was
    // missed, the ring most likely goes on the way it went.
    if (click && between != Unknown)
      forward = (between == 1) == (ab == Closed);
    rest = ab;
    between = Unknown;
    return !click ? Event::None : forward == (direction > 0) ? Event::Up : Event::Down;
  }
  Event button(bool down, uint32_t now) {
    constexpr uint32_t DebounceMs = 35;
    if (raw != down) {
      edge = now;
      raw = down;
    }
    if (pressed != raw && now - edge >= DebounceMs) {
      pressed = raw;
      if (pressed)
        return Event::Click;
    }
    return Event::None;
  }
};
} // namespace tapofon
