#pragma once
#include <ArduinoJson.h>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace tapofon {
constexpr size_t MaxLine = 383;
constexpr size_t MaxTitle = 70;
constexpr uint32_t OfflineMs = 5000;

enum class State { Waiting, Stop, Play, Pause };
struct Snapshot {
  State state = State::Waiting;
  int volume = -1;
  char title[MaxTitle + 1]{};
};

enum class Event { None, Up, Down, Click };
inline const char *encode(Event event) {
  switch (event) {
  case Event::Up:
    return "{\"step\":1}\n";
  case Event::Down:
    return "{\"step\":-1}\n";
  case Event::Click:
    return "{\"click\":true}\n";
  default:
    return "";
  }
}

// One short-lived document per record. Release the entire arena at the next LF.
class Arena final : public ArduinoJson::Allocator {
  static constexpr size_t Alignment = alignof(std::max_align_t);
  alignas(std::max_align_t) unsigned char storage[12288]{};
  size_t used = 0;

public:
  void reset() { used = 0; }
  void *allocate(size_t size) override {
    auto offset = ((used + sizeof(size_t) + Alignment - 1) / Alignment) * Alignment;
    if (offset > sizeof storage || size > sizeof storage - offset)
      return nullptr;
    auto *data = storage + offset;
    std::memcpy(data - sizeof size, &size, sizeof size);
    used = offset + size;
    return data;
  }
  void deallocate(void *) override {}
  void *reallocate(void *ptr, size_t size) override {
    if (!ptr)
      return allocate(size);
    size_t previous;
    std::memcpy(&previous, static_cast<unsigned char *>(ptr) - sizeof previous, sizeof previous);
    if (previous >= size)
      return ptr;
    void *result = allocate(size);
    if (result)
      std::memcpy(result, ptr, previous);
    return result;
  }
};

struct Input {
  const char *data;
  size_t length;
  size_t position = 0;
  int read() { return position < length ? static_cast<unsigned char>(data[position++]) : -1; }
};

class Receiver {
  char line[MaxLine]{};
  size_t length = 0;
  bool overflow = false;
  uint32_t last = 0;
  Arena arena;
  Snapshot current;

  bool decode() {
    // ArduinoJson accepts single-quoted strings and stops at the closing brace.
    // Keep quotes in titles but reject non-JSON delimiters and trailing bytes.
    bool quoted = false, escaped = false;
    for (size_t i = 0; i < length; ++i) {
      auto byte = static_cast<unsigned char>(line[i]);
      if (byte < 32 && (quoted || (byte != '\r' && byte != '\t')))
        return false;
      if (escaped) {
        escaped = false;
        continue;
      }
      if (byte == '\\' && quoted)
        escaped = true;
      if (byte == '"')
        quoted = !quoted;
      if (byte == '\'' && !quoted)
        return false;
    }
    arena.reset();
    JsonDocument doc(&arena);
    Input input{line, length};
    if (deserializeJson(doc, input, DeserializationOption::NestingLimit(4)))
      return false;
    for (size_t i = input.position; i < length; ++i)
      if (!std::strchr(" \t\r", line[i]))
        return false;
    if (!doc["state"].is<const char *>() || !doc["volume"].is<int>() ||
        !doc["title"].is<const char *>())
      return false;
    Snapshot next;
    const auto state = doc["state"].as<JsonString>();
    if (state.size() != std::strlen(state.c_str()))
      return false;
    if (state == "play")
      next.state = State::Play;
    else if (state == "pause")
      next.state = State::Pause;
    else if (state == "stop")
      next.state = State::Stop;
    else
      return false;
    next.volume = doc["volume"].as<int>();
    const auto title = doc["title"].as<JsonString>();
    if (next.volume < 0 || next.volume > 100 || title.size() > MaxTitle)
      return false;
    for (size_t i = 0; i < title.size(); ++i) {
      const auto c = title.c_str()[i];
      if (c < 32 || c > 126)
        return false;
      next.title[i] = c;
    }
    current = next;
    return true;
  }

public:
  bool feed(char c, uint32_t now) {
    if (c != '\n') {
      if (length < sizeof line)
        line[length++] = c;
      else
        overflow = true;
      return false;
    }
    const bool valid = !overflow && decode();
    if (valid)
      last = now;
    length = 0;
    overflow = false;
    return valid;
  }
  void disconnect() {
    length = 0;
    overflow = false;
    current = {};
  }
  const Snapshot &snapshot(uint32_t now) {
    if (current.state != State::Waiting && now - last >= OfflineMs)
      current = {};
    return current;
  }
};
} // namespace tapofon
