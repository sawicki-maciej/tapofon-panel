#pragma once
#include "protocol.hpp"
#include <atomic>
#include <cstdlib>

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

struct Touch {
  bool down = false;
  int x = 0, y = 0;
};

// The finger on the glass. A stroke to the side through the middle of the screen is a swipe. One
// contact gives at most one. A hand that turns the ring often slides along the edge of the glass
// before the first step, and that is no swipe. Nor is a stroke while the knob turns or after a
// press. The glass is also the button. A press can drag the finger along, but slower than a stroke.
// A firm stroke can close the button before it is long enough. So an early press waits. If a stroke
// follows, both are one swipe.
class Finger {
  static constexpr int Centre = 180, Middle = 110; // Ten pixels are about a millimetre.
  static constexpr int Stroke = 60, Flick = 15;
  static constexpr uint32_t StrokeMs = 400, FlickMs = 150, KnobMs = 300, HoldMs = 2000;
  static constexpr uint32_t EarlyMs = 120; // After the landing. A later press counts at once.
  bool down = false, open = false, middle = false, swiped = false, lifting = false;
  bool held = false; // An early press waits.
  int x = 0, y = 0, side = 0, height = 0;
  uint32_t landed = 0, early = 0, knob;

  Event swipe(int least, uint32_t ms, uint32_t now) {
    if (!open || !middle || now - landed > ms || std::abs(side) < least ||
        std::abs(side) <= std::abs(height))
      return Event::None;
    open = held = false;
    swiped = true;
    return side < 0 ? Event::Left : Event::Right;
  }

public:
  explicit Finger(uint32_t now) : knob(now - KnobMs) {}
  // Call with every reading of the glass.
  Event move(const Touch &touch, uint32_t now) {
    if (!touch.down) {
      // A single reading without the finger does not end the contact.
      const bool left = down && lifting;
      lifting = true;
      if (!left)
        return Event::None;
      // A quick finger is often gone after two or three readings. A tap does not move at all. While
      // a press waits, only a whole stroke counts.
      const Event flick = held ? Event::None : swipe(Flick, FlickMs, now);
      down = swiped = false;
      return flick;
    }
    lifting = false;
    if (!down) {
      down = true;
      open = now - knob >= KnobMs;
      middle = false;
      landed = now;
      x = touch.x;
      y = touch.y;
    }
    const int right = touch.x - Centre, low = touch.y - Centre;
    middle = middle || right * right + low * low < Middle * Middle;
    side = touch.x - x;
    height = touch.y - y;
    return swipe(Stroke, StrokeMs, now);
  }
  // Call for every turn and press. False means that the press comes from the finger that swiped, or
  // that it waits. A press of the stroke does not hold up the next one.
  bool turn(bool press, uint32_t now) {
    if (press && swiped && works(now))
      return false;
    if (press && down && open && now - landed < EarlyMs) {
      held = true;
      early = now;
      return false;
    }
    knob = now;
    open = false;
    return true;
  }
  // Call in every pass of the loop, because the glass may stop answering, and after its reading, so
  // that a stroke that is complete now wins. True if the press that waited counts now: its time is
  // over, the finger has left, or the knob turns.
  bool pressed(uint32_t now) {
    if (!held || (down && open && now - landed < EarlyMs))
      return false;
    if (open)
      knob = early;
    held = open = false;
    return true;
  }
  // True while a finger is at work on the glass. Something that stays longer must not keep the
  // screen lit, and a hand on the knob lights it by its turns and presses.
  bool works(uint32_t now) const { return down && (open || swiped) && now - landed < HoldMs; }
};
} // namespace tapofon
