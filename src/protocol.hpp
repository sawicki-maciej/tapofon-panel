#pragma once
#include <ArduinoJson.h>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "media.hpp"

namespace tapofon {
enum class Event { None, Up, Down, Click, Left, Right };
inline const char *encode(Event event) {
  switch (event) {
  case Event::Up:
    return "{\"step\":1}\n";
  case Event::Down:
    return "{\"step\":-1}\n";
  case Event::Click:
    return "{\"click\":true}\n";
  case Event::Left:
    return "{\"swipe\":-1}\n";
  case Event::Right:
    return "{\"swipe\":1}\n";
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

  bool decode(uint32_t now) {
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
    if (doc["rgb"].is<const char *>() && doc["cover"].is<const char *>()) {
      auto id = doc["cover"].as<JsonString>();
      auto data = doc["rgb"].as<JsonString>();
      return id.size() == 8 && data.size() == 4 * Side && doc["row"].is<unsigned>() &&
             cover.accept(id.c_str(), doc["row"].as<unsigned>(), data.c_str());
    }
    if (!doc["state"].is<const char *>() || !doc["volume"].is<int>())
      return false;
    Snapshot next;
    next.rich = doc["v"].is<int>() && doc["v"].as<int>() == 2;
    if (!next.rich && !doc["v"].isUnbound())
      return false;
    if (!next.rich && length > 383)
      return false;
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
    auto label = [&](const char *name, Label &field) {
      if (!doc[name].is<const char *>())
        return false;
      auto value = doc[name].as<JsonString>();
      return copyLabel(field, value.c_str(), value.size(), next.rich);
    };
    if (next.volume < 0 || next.volume > 100 || !label("title", next.title))
      return false;
    if (next.rich) {
      if (!label("artist", next.artist) || !label("album", next.album) ||
          !doc["art"].is<const char *>() || !doc["elapsed"].is<uint32_t>() ||
          !doc["duration"].is<uint32_t>() || !doc["track"].is<uint32_t>() ||
          !doc["count"].is<uint32_t>())
        return false;
      next.elapsed = doc["elapsed"].as<uint32_t>();
      next.duration = doc["duration"].as<uint32_t>();
      next.track = doc["track"].as<uint32_t>();
      next.count = doc["count"].as<uint32_t>();
      auto art = doc["art"].as<JsonString>();
      if (art.size()) {
        if (art.size() != 8 || !hexString(art.c_str(), 8))
          return false;
        if (next.active())
          std::memcpy(next.art, art.c_str(), 9);
      }
    }
    cover.select(next.art);
    last = now;
    current = next;
    return true;
  }

public:
  Cover cover;
  bool feed(char c, uint32_t now) {
    if (c != '\n') {
      if (length < sizeof line)
        line[length++] = c;
      else
        overflow = true;
      return false;
    }
    const bool valid = !overflow && decode(now);
    length = 0;
    overflow = false;
    return valid;
  }
  void disconnect() {
    length = 0;
    overflow = false;
    current = {};
    cover.select("");
  }
  const Snapshot &snapshot(uint32_t now) {
    if (current.state != State::Waiting && now - last >= OfflineMs)
      disconnect();
    return current;
  }
};

// The USB driver reports losses of a few milliseconds that never happened. The chip and the host
// count milliseconds on separate clocks, and the driver misses frames whenever the two drift past
// each other (espressif/esp-idf#19360). Only a loss that lasts ends the session.
class Link {
  bool up = false;
  uint32_t seen = 0;

public:
  enum class Change { None, Opened, Lost };
  Change update(bool online, uint32_t now) {
    if (online)
      seen = now;
    if (online == up || (!online && now - seen < LossMs))
      return Change::None;
    up = online;
    return up ? Change::Opened : Change::Lost;
  }
  bool online() const { return up; }
};
} // namespace tapofon
