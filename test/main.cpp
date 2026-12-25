#include "controls.hpp"
#include "light.hpp"
#include <cassert>
#include <cmath>
#include <fstream>
#include <string>
#include <utility>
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
  assert(events[6] + "\n" == encode(Event::Left));
  assert(events[7] + "\n" == encode(Event::Right));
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
  full.resize(383, ' ');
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
  // Independent CRC from zlib for 4096 red/green/blue/white groups.
  auto rich = valid.back();
  rich.replace(rich.find("1234abcd"), 8, "3d57817c");
  assert(send(rich, 6000));
  const auto &view = rx.snapshot(6000);
  assert(view.rich && view.progressAngle() == 72 && std::string(view.artist) == "Łódź");
  assert(std::string(view.title) == "ĄĆĘŁŃÓŚŹŻąćęłńóśźż");
  char req[64];
  assert(rx.cover.request(req, 6001));
  assert(!rx.cover.request(req, 6002));
  assert(rx.cover.request(req, 6601));
  for (auto line : fixtures("row.invalid"))
    assert(!send(line, 6602));
  auto row = fixtures("row.valid")[0];
  assert(!send(row, 6603)); // stale ID
  row.replace(row.find("1234abcd"), 8, "3d57817c");
  assert(send(row, 6604));
  assert(!send(row, 6605)); // duplicate
  assert(!rx.cover.image());
  for (unsigned n = 1; n < 128; ++n) {
    auto line = row;
    line.replace(line.find("\"row\":0") + 6, 1, std::to_string(n));
    assert(send(line, 6606 + n));
  }
  assert(rx.cover.image() && rx.cover.image()[0] == 0xf800 && rx.cover.image()[1] == 0x07e0);
  assert(!rx.cover.request(req, 7600));
  assert(rx.snapshot(11000).state == State::Waiting);
  assert(!rx.cover.image());
  rx.cover.select("00000000");
  std::string zeros(Side * 4, '0');
  for (unsigned i = 0; i < Side; ++i)
    assert(rx.cover.accept("00000000", i, zeros.c_str()) == (i + 1 < Side));
  assert(!rx.cover.image() && rx.cover.request(req, 11001));
  assert(std::string(req).find("\"row\":0") != std::string::npos);
  Overlay overlay;
  assert(!overlay.visible(0));
  overlay.turn(UINT32_MAX - 100);
  assert(overlay.visible(0) && !overlay.visible(2200));
  Label text;
  assert(!copyLabel(text, "\xc4", 1, true));
  assert(!copyLabel(text, "ą", 2, false));
  assert(copyLabel(text, "Łódź", std::strlen("Łódź"), true));
  Snapshot huge;
  huge.state = State::Play;
  huge.elapsed = UINT32_MAX - 1;
  huge.duration = UINT32_MAX;
  assert(huge.progressAngle() == 359);
  // A false loss of a few milliseconds keeps the session. A lasting one ends it once.
  using Change = Link::Change;
  Link link;
  assert(link.update(false, 0) == Change::None);
  assert(link.update(true, UINT32_MAX - 5) == Change::Opened);
  assert(link.update(false, UINT32_MAX - 2) == Change::None);
  assert(link.update(false, 1) == Change::None);
  assert(link.update(true, 4) == Change::None);
  assert(link.update(false, 1003) == Change::None && link.online());
  assert(link.update(false, 1004) == Change::Lost && !link.online());
  assert(link.update(false, 1005) == Change::None);
  assert(link.update(true, 1006) == Change::Opened);
  // Clicks in both directions and presses keep their order. The oldest stay if the loop is late.
  Events queue;
  assert(queue.pop() == Event::None);
  for (int round = 0; round < 50; ++round) {
    for (const Event event : {Event::Up, Event::Click, Event::Down})
      queue.push(event);
    for (const Event event : {Event::Up, Event::Click, Event::Down, Event::None})
      assert(queue.pop() == event);
  }
  for (int i = 0; i < 65; ++i)
    queue.push(i < 64 ? Event::Up : Event::Down);
  for (int i = 0; i < 64; ++i)
    assert(queue.pop() == Event::Up);
  assert(queue.pop() == Event::None);
  Knob knob;
  // Net number of clicks for a series of contact states.
  auto turn = [&](const std::vector<int> &states, int direction = 1) {
    int sum = 0;
    for (int ab : states) {
      auto event = knob.rotate(ab, direction);
      sum += event == Event::Up ? 1 : event == Event::Down ? -1 : 0;
    }
    return sum;
  };
  // The first rest position is only the start, also if the ring was held between two clicks.
  assert(turn({1, 1, 3, 3}) == 0);
  // One click each: from both contacts open to both closed, and on to both open.
  assert(turn({1, 1, 0, 0}) == 1 && turn({2, 3}) == 1);
  assert(turn({2, 0}) == -1 && turn({1, 3}) == -1);
  assert(turn({1, 0, 2, 3, 1, 0}, -1) == -3 && turn({1, 3, 2, 0, 1, 3}, -1) == 3);
  // Contact bounce and half a click forth and back are not a click, in both rest positions.
  assert(turn({1, 3, 1, 3, 2, 3}) == 0);
  assert(turn({1, 3, 1, 0, 1, 0}) == 1 && turn({2, 0, 2, 0, 1, 0}) == 0);
  // A missed state between two clicks costs nothing: the ring goes on the way it went.
  assert(turn({3, 0, 2, 3, 0}) == 4);
  assert(turn({1, 3, 0, 3, 2, 0}) == -4);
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
  // The finger, read every ten milliseconds. The clock passes its wrap in the first strokes.
  uint32_t now = UINT32_MAX - 1000;
  Finger finger(now);
  assert(!finger.pressed(now));
  using Moves = std::vector<Event>;
  Moves found;
  auto read = [&](const Touch &touch) {
    if (const auto event = finger.move(touch, now); event != Event::None)
      found.push_back(event);
    if (finger.pressed(now))
      found.push_back(Event::Click);
    now += 10;
  };
  auto hold = [&](int x, int y, int readings = 1) {
    for (int i = 0; i < readings; ++i)
      read({true, x, y});
  };
  auto lift = [&](int readings = 2) {
    for (int i = 0; i < readings; ++i)
      read({});
    return std::exchange(found, {});
  };
  auto stroke = [&](int fromX, int fromY, int toX, int toY, int readings) {
    for (int i = 0; i <= readings; ++i)
      hold(fromX + (toX - fromX) * i / readings, fromY + (toY - fromY) * i / readings);
  };
  const Moves none, left{Event::Left}, right{Event::Right};
  for (const int readings : {1, 5, 15, 50, 90}) {
    stroke(250, 180, 110, 190, readings);
    assert(lift() == left);
    stroke(110, 180, 250, 170, readings);
    assert(lift() == right);
  }
  // Too short, too slow, and up or down.
  stroke(180, 180, 121, 180, 20);
  assert(lift() == none);
  stroke(180, 180, 120, 180, 20);
  assert(lift() == left);
  stroke(280, 180, 80, 180, 400);
  assert(lift() == none);
  // A press drags the finger along, as fast as in a recording. It stays a press.
  stroke(242, 180, 178, 180, 57);
  assert(finger.turn(true, now) && lift() == none);
  now += 300;
  stroke(180, 300, 190, 60, 10);
  assert(lift() == none);
  stroke(100, 100, 220, 220, 10);
  assert(lift() == none);
  stroke(100, 100, 220, 210, 10);
  assert(lift() == right);
  // Across the whole screen at any height of the middle, as recorded on the device.
  for (const int height : {-90, -60, 0, 60, 90}) {
    stroke(350, 200 + height, 20, 160 + height, 10);
    assert(lift() == left);
    stroke(10, 170 + height, 350, 190 + height, 10);
    assert(lift() == right);
  }
  // A hand on the ring: the finger slides along the edge before the first step. The last path is
  // from a recording, turned by a quarter so that it runs along the upper edge.
  for (const int radius : {130, 150, 175})
    for (const int from : {180, 225, 270, 0, 45, 90})
      for (const int turn : {-90, 90}) {
        for (int i = 0; i <= 45; ++i) {
          const double angle = (from + turn * i / 45.0) * 3.14159265 / 180;
          hold(180 + std::lround(radius * std::cos(angle)),
               180 + std::lround(radius * std::sin(angle)));
        }
        assert(lift() == none);
      }
  const int slide[][2] = {{109, 58}, {117, 54}, {146, 44}, {194, 39}, {218, 39},
                          {229, 43}, {240, 48}, {247, 50}, {251, 50}, {255, 47}};
  for (const auto &at : slide)
    hold(at[0], at[1], 6);
  assert(lift() == none);
  // Quick strokes as recorded on the device: the finger is gone after 10 to 40 ms.
  for (const int to : {219, 281}) {
    hold(250, 206);
    hold(250 + (to - 250) / 8, 206);
    hold(to, 207, 2);
    assert(lift(1) == none && lift(1) == (to < 250 ? left : right) && lift() == none);
  }
  hold(233, 189);
  hold(255, 189);
  assert(lift() == right);
  // Taps moved by one pixel in the recording. A resting finger drifts slowly.
  for (const int readings : {1, 4, 7}) {
    hold(216, 205, readings);
    hold(202, 203);
    assert(lift() == none);
  }
  stroke(200, 180, 160, 180, 15);
  assert(lift() == none);
  // At the edge, downwards, or with a hand on the knob a quick stroke is none.
  stroke(300, 60, 330, 62, 2);
  assert(lift() == none);
  stroke(180, 150, 190, 190, 2);
  assert(lift() == none);
  const Moves click{Event::Click};
  stroke(200, 180, 160, 180, 2);
  assert(finger.turn(false, now) && lift() == none);
  now += 300;
  stroke(200, 180, 160, 180, 2);
  assert(!finger.turn(true, now) && lift() == click);
  now += 300;
  // One contact gives one swipe, forth and back, and also if a reading in between is missed.
  stroke(250, 180, 110, 180, 10);
  stroke(110, 180, 250, 180, 10);
  assert(lift() == left);
  stroke(250, 180, 200, 180, 5);
  assert(lift(1) == none);
  stroke(200, 180, 110, 180, 5);
  stroke(110, 180, 20, 180, 5);
  assert(lift() == left);
  // Two strokes in quick succession are two swipes.
  for (int i = 0; i < 2; ++i) {
    stroke(250, 180, 110, 180, 8);
    assert(lift() == left);
  }
  // The loop saw only the beginning and the end of a stroke.
  hold(250, 180);
  now += 150;
  hold(120, 180);
  assert(lift() == left);
  // A hand on the knob: a turn or a press before the stroke is complete, or just before the touch.
  for (const bool press : {false, true}) {
    hold(250, 180, 12);
    stroke(250, 180, 200, 180, 5);
    assert(finger.works(now) && finger.turn(press, now) && !finger.works(now));
    stroke(200, 180, 60, 180, 5);
    assert(!finger.works(now) && lift() == none);
    assert(finger.turn(press, now));
    now += 200;
    stroke(250, 180, 110, 180, 5);
    assert(lift() == none);
    now += 100;
    stroke(250, 180, 110, 180, 5);
    assert(lift() == left);
  }
  // A press at the end of a swipe belongs to it. Turns, and presses after it, always count.
  stroke(250, 180, 110, 180, 10);
  assert(!finger.turn(true, now) && finger.turn(false, now) && !finger.turn(true, now));
  assert(lift() == left && finger.turn(true, now));
  now += 300;
  for (int i = 0; i < 3; ++i) {
    stroke(250, 180, 110, 180, 10);
    assert(!finger.turn(true, now) && lift() == left);
  }
  stroke(250, 180, 110, 180, 10);
  hold(110, 180, 300);
  assert(finger.turn(true, now) && lift() == left);
  // A firm stroke closes the button early. That is one swipe and no press.
  now += 300;
  for (const int early : {1, 3, 6}) {
    hold(350, 180, early);
    assert(!finger.turn(true, now) && finger.works(now) && lift(1) == none);
    stroke(350, 180, 110, 180, 5);
    assert(lift() == left);
  }
  // Without a stroke the press comes out 120 ms after the landing, or when the finger leaves.
  hold(200, 180, 3);
  assert(!finger.turn(true, now));
  hold(200, 180, 9);
  assert(found.empty());
  hold(200, 180);
  assert(std::exchange(found, {}) == click);
  stroke(200, 180, 60, 180, 5);
  assert(lift() == none);
  now += 300;
  hold(200, 180, 3);
  assert(!finger.turn(true, now));
  hold(259, 180, 2);
  assert(lift() == click);
  // The same if the glass stops answering after the landing. The clock passes its wrap.
  now = UINT32_MAX - 50;
  hold(200, 180);
  assert(!finger.turn(true, now) && !finger.pressed(now));
  now += 109;
  assert(!finger.turn(true, now) && !finger.pressed(now));
  assert(finger.pressed(now + 1) && !finger.pressed(now + 1) && lift() == none);
  // A turn does not wait, and the press comes out with it. The turn holds up the next stroke.
  now += 300;
  hold(200, 180);
  assert(!finger.turn(true, now));
  hold(200, 180, 5);
  const uint32_t turned = now;
  assert(finger.turn(false, now) && finger.pressed(now) && lift() == none);
  now = turned + 299;
  stroke(250, 180, 110, 180, 5);
  assert(lift() == none);
  // No stroke can follow a turn in the same contact, so a press then counts at once.
  hold(200, 180);
  assert(finger.turn(false, now) && finger.turn(true, now) && lift() == none);
  // The press holds up the next stroke for as long as any other: 300 ms from the time it came.
  for (const uint32_t later : {299, 300}) {
    now += 300;
    hold(200, 180);
    const uint32_t press = now;
    assert(!finger.turn(true, now));
    hold(200, 180, 12);
    assert(lift() == click);
    now = press + later;
    stroke(250, 180, 110, 180, 5);
    assert(lift() == (later < 300 ? none : left));
  }
  // Something that stays on the glass counts as a finger for two seconds.
  now += 300;
  hold(180, 180, 200);
  assert(!finger.works(now) && finger.works(now - 1));
  hold(180, 180, 1000);
  assert(!finger.works(now) && lift() == none);
  hold(180, 180);
  assert(finger.works(now) && lift() == none && !finger.works(now));
  // The backlight. Start close to the end of the millisecond counter to cover its wrap.
  now = UINT32_MAX - 100000;
  Light light(now);
  // Runs the loop for a while and returns the light at the end. It may only rise if told so.
  auto wait = [&](uint32_t ms, bool music, bool rises = false) {
    float before = light.update(music, now), after = before;
    for (uint32_t i = 0; i < ms; ++i) {
      after = light.update(music, ++now);
      assert(after >= 0 && after <= 1 && (rises ? after >= before : after <= before));
      before = after;
    }
    return after;
  };
  // A start without music comes on dimmed and goes dark after four minutes.
  const float dim = wait(300, false, true);
  assert(dim > 0.1f && dim < 0.15f);
  assert(wait(239699, false) == dim);
  assert(wait(1000, false) < dim);
  assert(wait(1600, false) == 0);
  // The first movement in the dark only wakes the screen, however long the turn is.
  assert(!light.touch(false, now));
  assert(wait(100, false, true) > 0);
  for (int i = 0; i < 20; ++i) {
    assert(!light.touch(false, now));
    wait(90, false, true);
  }
  assert(wait(210, false, true) == 1);
  assert(light.touch(false, now));
  // Dimmed 40 seconds after the last use, dark four minutes after it.
  assert(wait(39999, false) == 1);
  assert(wait(1501, false) == dim);
  assert(light.touch(false, now));
  assert(wait(200, false, true) == 1);
  assert(wait(239800, false) == dim);
  // The screen can still be seen while it goes dark. A press then works at once.
  assert(wait(1000, false) > 0);
  assert(light.touch(true, now));
  assert(wait(200, false, true) == 1);
  assert(wait(242300, false) == 0);
  // In the dark a second press counts at once, but a slip of the ring belongs to the press.
  for (const bool first : {true, false})
    for (const bool second : {true, false}) {
      assert(!light.touch(first, now));
      wait(100, false, true);
      assert(light.touch(second, now) == (first && second));
      assert(wait(300, false, true) == 1);
      assert(wait(242200, false) == 0);
    }
  // The second press also counts at once if the ring slipped before or between the presses. The
  // screen may still be dark then, and the loop may see all of it at the same time.
  for (const uint32_t gap : {0, 2, 100})
    for (const auto &moves : std::vector<std::vector<bool>>{
             {true, true}, {true, false, true}, {false, true, true}, {true, false, false, true}}) {
      for (size_t i = 0; i < moves.size(); ++i) {
        assert(light.touch(moves[i], now) == (i + 1 == moves.size()));
        assert(!light.rests(now));
        wait(gap, false, true);
      }
      // From then on everything counts, and in the next dark phase a first press only wakes again.
      assert(light.touch(false, now) && light.touch(true, now));
      assert(wait(300, false, true) == 1 && light.rests(now));
      assert(wait(242200, false) == 0);
    }
  // Weeks later it is still dark. Music wakes it and keeps it bright. The time runs from its end.
  now += UINT32_MAX - 1000;
  assert(wait(2000, false) == 0);
  now += UINT32_MAX / 2;
  assert(wait(300, true, true) == 1);
  assert(wait(3600000, true) == 1 && light.touch(false, now));
  assert(wait(39999, false) == 1);
  assert(wait(1501, false) == dim);
  assert(wait(300, true, true) == 1);
}
