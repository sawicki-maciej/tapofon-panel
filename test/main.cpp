#include "controls.hpp"
#include <cassert>
#include <fstream>
#include <string>
#include <vector>

using namespace tapofon;
std::vector<std::string> fixtures(const std::string &name) {
  std::ifstream file("protocol/" + name + ".jsonl");
  assert(file);
  std::string line;
  std::vector<std::string> result;
  while (std::getline(file, line))
    result.push_back(line);
  assert(!result.empty());
  return result;
}

int main() {
  Receiver rx;
  auto send = [&](const std::string &line, uint32_t now = 0) {
    for (char c : line)
      assert(!rx.feed(c, now));
    return rx.feed('\n', now);
  };
  auto events = fixtures("event.valid");
  assert(events[0] + "\n" == encode(Event::Up));
  assert(events[1] + "\n" == encode(Event::Down));
  assert(events[2] + "\n" == encode(Event::Click));
  auto valid = fixtures("status.valid");
  for (auto &s : valid)
    assert(send(s));
  for (auto &s : fixtures("status.invalid"))
    assert(!send(s));
  assert(!send(""));
  assert(!send("{bad"));
  assert(!send(valid[0] + "garbage"));
  assert(!send(valid[0] + valid[1]));
  assert(!send("{'state':'play','volume':1,'title':''}"));
  auto full = valid[0];
  full.resize(MaxLine, ' ');
  assert(send(full));
  assert(!send(full + " "));
  assert(!send(std::string(4096, 'x') + valid[0]));
  assert(send(valid[0] + "\r", UINT32_MAX - 200));
  assert(rx.snapshot(1000).state == State::Play);
  assert(rx.snapshot(1000).volume == 27);
  assert(!send("{}", 4500));
  assert(rx.snapshot(4799).state == State::Waiting);
  assert(send(valid[1], 5000));
  assert(std::string(rx.snapshot(5010).title) == "A \"track\"");
  rx.feed('{', 5500);
  rx.disconnect();
  assert(rx.snapshot(5600).state == State::Waiting);
  assert(send(valid[2], 5600));
  assert(rx.snapshot(5601).state == State::Stop);
  Knob knob(0);
  Event turn = Event::None;
  for (auto ab : {2, 3, 1, 0})
    turn = knob.rotate(ab, 1);
  assert(turn == Event::Up);
  for (auto ab : {1, 3, 2, 0})
    turn = knob.rotate(ab, 1);
  assert(turn == Event::Down);
  for (auto ab : {1, 0, 3, 0, 1, 0})
    assert(knob.rotate(ab, 1) == Event::None);
  assert(knob.button(true, 10) == Event::None);
  assert(knob.button(false, 15) == Event::None);
  assert(knob.button(true, 20) == Event::None);
  assert(knob.button(true, 54) == Event::None);
  assert(knob.button(true, 55) == Event::Click);
  assert(knob.button(true, 100) == Event::None);
  assert(knob.button(false, 120) == Event::None);
  assert(knob.button(false, 170) == Event::None);
  assert(knob.button(true, 200) == Event::None);
  assert(knob.button(true, 240) == Event::Click);
}
