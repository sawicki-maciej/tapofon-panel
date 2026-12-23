#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace tapofon {
constexpr size_t MaxText = 70;
constexpr size_t Side = 128;
constexpr size_t Batch = 4;
constexpr size_t MaxLine = 1023;
constexpr uint32_t OfflineMs = 5000;
constexpr uint32_t LossMs = 1000;
using Label = char[MaxText * 2 + 1];

enum class State { Waiting, Stop, Play, Pause };
struct Snapshot {
  State state = State::Waiting;
  int volume = -1;
  Label title{}, artist{}, album{};
  uint32_t elapsed = 0, duration = 0, track = 0, count = 0;
  char art[9]{};
  bool rich = false;
  bool active() const { return state == State::Play || state == State::Pause; }
  unsigned progressAngle() const {
    if (!active() || !duration)
      return 0;
    return elapsed >= duration ? 360 : static_cast<unsigned>(uint64_t(elapsed) * 360 / duration);
  }
};

enum class Mark { None, Acute, Dot, Stroke, Tail };
struct Letter {
  char base;
  Mark mark;
};
// Match the two UTF-8 bytes together, including both forms of Z with a mark.
inline Letter letter(const char *p) {
  if (*p >= 32 && static_cast<unsigned char>(*p) <= 126)
    return {*p, Mark::None};
  static constexpr char pairs[] = "ĄąĘęŁłŻżĆćŃńÓóŚśŹź";
  static constexpr char bases[] = "AaEeLlZzCcNnOoSsZz";
  for (size_t i = 0; i < sizeof(bases) - 1; ++i) {
    if (p[0] == pairs[2 * i] && p[1] == pairs[2 * i + 1])
      return {bases[i], i < 4   ? Mark::Tail
                        : i < 6 ? Mark::Stroke
                        : i < 8 ? Mark::Dot
                                : Mark::Acute};
  }
  return {0, Mark::None};
}
inline bool copyLabel(Label &to, const char *s, size_t size, bool rich) {
  if (!s || size >= sizeof to || size != std::strlen(s))
    return false;
  size_t count = 0;
  for (size_t i = 0; i < size;) {
    auto ch = letter(s + i);
    if (!ch.base || ++count > MaxText || (!rich && ch.mark != Mark::None))
      return false;
    i += ch.mark == Mark::None ? 1 : 2;
  }
  std::memcpy(to, s, size + 1);
  return true;
}

inline int nibble(char c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  return -1;
}
inline bool hexString(const char *p, size_t n) {
  if (!p)
    return false;
  for (size_t i = 0; i < n; ++i)
    if (nibble(p[i]) < 0)
      return false;
  return p[n] == 0;
}
inline uint32_t crcByte(uint32_t crc, uint8_t byte) {
  crc ^= byte;
  for (int bit = 0; bit < 8; ++bit)
    crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
  return crc;
}

class Cover {
  uint16_t pixels[Side * Side]{};
  char id[9]{};
  unsigned next = 0, requested = 0;
  uint32_t crc = UINT32_MAX, sent = 0;
  void restart() {
    next = requested = 0;
    crc = UINT32_MAX;
  }

public:
  void select(const char *key) {
    if (std::strcmp(id, key) == 0)
      return;
    restart();
    std::snprintf(id, sizeof id, "%s", key);
  }
  const uint16_t *image() const { return next == Side ? pixels : nullptr; }
  bool request(char (&out)[64], uint32_t now) {
    if (!id[0] || next == Side || (next < requested && now - sent < 600))
      return false;
    std::snprintf(out, sizeof out, "{\"cover\":\"%s\",\"row\":%u}\n", id, next);
    requested = next + Batch;
    sent = now;
    return true;
  }
  bool accept(const char *key, unsigned row, const char *rgb) {
    if (!id[0] || row >= Side || row != next || std::strcmp(key, id) != 0 ||
        !hexString(rgb, Side * 4))
      return false;
    for (size_t x = 0; x < Side; ++x, rgb += 4) {
      auto high = uint8_t(nibble(rgb[0]) * 16 + nibble(rgb[1]));
      auto low = uint8_t(nibble(rgb[2]) * 16 + nibble(rgb[3]));
      pixels[row * Side + x] = uint16_t(high << 8) | low;
      crc = crcByte(crcByte(crc, high), low);
    }
    if (++next == Side) {
      char check[9];
      std::snprintf(check, sizeof check, "%08lx", static_cast<unsigned long>(~crc));
      if (std::strcmp(check, id) != 0) {
        restart();
        return false;
      }
    }
    return true;
  }
};

class Overlay {
  bool turned = false;
  uint32_t since = 0;

public:
  void turn(uint32_t now) {
    since = now;
    turned = true;
  }
  bool visible(uint32_t now) {
    if (now - since >= 2200)
      turned = false;
    return turned;
  }
};
} // namespace tapofon
