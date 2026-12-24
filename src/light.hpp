#pragma once
#include <cstdint>

namespace tapofon {
// The backlight. Music keeps the screen bright. Without music it dims and then goes dark. Only
// music, a touch, a turn or a press brightens it again. A start of the panel does not, because it
// can be a restart of the Pi at night: the screen comes on dimmed.
class Light {
  enum class Level { Dark, Dim, Full };
  static constexpr uint32_t DimMs = 40000, DarkMs = 240000;
  static constexpr uint32_t WakeMs = 300, BrightenMs = 200, FadeMs = 1500, DarkenMs = 2500;
  static constexpr uint32_t RestMs = 300;
  static constexpr float Visible = 0.02f;
  Level level = Level::Dim;
  bool waking = false, pressed = false;
  float shown = 0, from = 0;
  uint32_t used, begin, length = WakeMs, moved = 0;

  // The eye judges brightness roughly by the square root of the light, so fades run on that scale.
  // The dimmed screen gives about an eighth of the full light.
  static constexpr float target(Level value) {
    return value == Level::Full ? 1.0f : value == Level::Dim ? 0.35f : 0.0f;
  }
  void fade(Level next, uint32_t ms, uint32_t now) {
    if (level == next)
      return;
    level = next;
    from = shown;
    begin = now;
    length = ms;
  }
  void brighten(uint32_t now) {
    used = now;
    fade(Level::Full, shown < Visible ? WakeMs : BrightenMs, now);
  }

public:
  explicit Light(uint32_t now) : used(now), begin(now) {}
  bool rests(uint32_t now) const { return now - moved >= RestMs; }
  // Call for every turn and press, and while a finger is on the glass. False means that it only
  // wakes the dark screen. Everything up to the next rest is one movement, so a longer turn, a
  // press with a slip of the ring or a swipe wakes it only once. The second press of a movement
  // counts at once.
  bool touch(bool press, uint32_t now) {
    if (rests(now)) {
      waking = shown < Visible;
      pressed = false;
    } else if (press && pressed) {
      waking = false;
    }
    moved = now;
    pressed = pressed || press;
    brighten(now);
    return !waking;
  }
  // The share of the full light, from 0 to 1.
  float update(bool music, uint32_t now) {
    if (music)
      brighten(now);
    else if (level == Level::Full && now - used >= DimMs)
      fade(Level::Dim, FadeMs, now);
    else if (level == Level::Dim && now - used >= DarkMs)
      fade(Level::Dark, DarkenMs, now);
    if (now - begin >= length)
      length = 0;
    const float left = length ? 1 - static_cast<float>(now - begin) / length : 0;
    shown = target(level) + (from - target(level)) * left * left;
    return shown * shown;
  }
};
} // namespace tapofon
