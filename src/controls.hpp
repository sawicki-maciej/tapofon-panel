#pragma once
#include "protocol.hpp"

namespace tapofon {
class Knob {
  uint8_t previous;
  int travel = 0;
  bool raw = false, pressed = false;
  uint32_t edge = 0;

public:
  explicit Knob(uint8_t initial) : previous(initial) {}
  Event rotate(uint8_t ab, int direction) {
    if (ab == previous)
      return Event::None;
    // A diagonal transition means an edge was missed. Discard a partial detent.
    if ((ab ^ previous) == 3)
      travel = 0;
    else
      travel += ((previous >> 1) ^ (ab & 1)) ? -direction : direction;
    previous = ab;
    if (travel > -4 && travel < 4)
      return Event::None;
    Event result = travel > 0 ? Event::Up : Event::Down;
    travel = 0;
    return result;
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
