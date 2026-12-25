# Panel bench record

Record date, Git commit, board revision, flash size, host version and pass/fail.
Omit serial numbers, addresses and backups. Repeat the list for a new board and after
a change of the firmware. Results are at the end.

- [ ] Verify and save a factory backup before writing. Confirm the new image by readback.
- [ ] USB power without a player shows “Czekam na Pi”.
- [ ] With the Pi service stopped, send a status example from [the protocol](../PROTOCOL.md)
      using LF in a serial monitor. Check clipping and wait five seconds for timeout.
- [ ] Close the monitor and start the service. Stop shows “Przyłóż kartę”.
- [ ] Confirm one event per detent, also in a fast turn. The contacts rest open in one
      detent and closed in the next. Clockwise sends +1. If reversed, set
      Direction to -1 in src/board/display.hpp and rebuild. Verify the volume limits configured on the Pi.
- [ ] Confirm a single press toggles pause, a held press does not repeat and a
      stopped playlist stays silent. Compare with `mpc status`.
- [ ] Swipe across the middle of the screen in both directions, in about half a second and
      fast. Each swipe changes the track once, to the left to the next one. Turn the knob
      with the fingers on the edge of the glass and press the screen. The track must stay.
- [ ] Disconnect USB during playback. Cards should keep working. Reconnect in the
      same socket and check `journalctl -b -u tapofon-paneld` privately.
- [ ] With the screen lit, cut the USB power for five seconds, five times. The picture
      must return every time. A working knob does not prove a working screen.
- [ ] Stop the music and leave the knob alone. The screen dims after 40 seconds and goes
      dark after four minutes, with the power LED off. Look at it in a dark room.
- [ ] Turn the knob on the dark screen. It lights up and the volume stays as it was. The
      next turn counts. Do the same with a press and with a swipe on the dark screen:
      playback stays as it was until the next one. Music started by a card lights the
      screen too.
- [ ] Verify panel reset, Pi reboot and power cycling. Test the ring and cable
      before closing the enclosure.

- [ ] Inspect all Polish letters in “ĄĆĘŁŃÓŚŹŻ ąćęłńóśźż” and the clipping of long labels.
- [ ] Compare the displayed title, artist, album, time and queue position with MPD.
      The outer ring should stop on pause and reset for a new track.
- [ ] Use a red/green/blue reference cover. Verify channel order, orientation,
      no partial images and the note fallback with a missing or corrupt image.
- [ ] Turn the knob during a transfer. After 2.2 seconds the art should return.
      Unplug the USB cable mid-transfer and check full recovery on reconnect.
- [ ] Try a legacy Pi. Confirm an ASCII title and working buttons without artwork.

## 2026-12-23 and 24: first installation

- Board: CrowPanel 1.46", ESP32-S3 revision v0.2, 16 MB flash. The revision printed on
  the board has not been read yet.
- Firmware A: the source of `f4f8bd5`, image SHA-256
  `cbc638d74c23c70751a1ad377a8a6b93af75e5f3aa60ba108818f911312470b8`
- Firmware B: the source of `17e96dc`, image SHA-256
  `d7340d093870328c11b6e1b468156cd688770203dc8f9ece1bfd1cf67e001131`
- Bench builds of A and B add counters and simulated contacts of the knob. The one of A
  was made before the last corrections of A, with the same decoder of the knob.
- Tools: Arduino CLI 1.3.1, ESP32 core 3.3.2, esptool 5.2.0, OpenOCD 0.12.0
- Player: Raspberry Pi 5 Model B Rev 1.0, tapofon-pi5 `e9c3835` with a knob range of 0
  to 80% of the player's volume. In most checks of A and in all of B a test program took
  the part of the player.

### On the device

Nobody looked at the glass during these checks. "Awake" is the answer of the display
controller. Dimmed and dark are values of the backlight output. Turns with firmware A
and B were written into the program, and so were presses close to a turn. Other presses
pulled the contact of the button to ground. In rows marked "player" a test program took
the part of the panel.

| Check | Firmware | Result |
|---|---|---|
| Factory backup | | read before the first write and compared with the chip |
| New image | A | all 16 MB compared with the chip, equal |
| New application | B | compared with the chip, equal |
| Status examples, limits, lost rows, wrong checksums, timeouts, reset | A, B | 30 of 30 checks passed |
| Old protocol without artwork | A, B | status accepted, presses and turns sent, no cover requested |
| Direction, by hand | bench A | clockwise sends +1 |
| Clicks of the ring by hand, slow and fast | bench A | 99 of 99 sent, down to 8 ms apart |
| Clicks, 20 to 333 a second, half of them during cover transfers | bench A | 8,000 of 8,000 sent |
| Clicks in random directions, 50 to 333 a second, and presses, half of them during cover transfers | bench B¹ | 7,300 of 7,300 clicks and 250 of 250 presses in their order |
| Volume limits | player | stop at 0 and 80% of the player, shown as 0 and 100 |
| Press | A | 6 of 6 toggled pause |
| Press, compared with `mpc status` | player | toggles pause, silent with a stopped or empty queue |
| Press held for 10 seconds | A, B | one record, no repeat |
| USB data or port power off by software for 3 to 4 seconds during playback | A | the player's clock goes on, the panel returns with the cover. Nobody listened |
| Connector at the panel pulled by hand for 3 min 39 s, music paused | A | the session returned by itself |
| Port power off for 0.3 to 60 seconds | A | awake after 15 of 15 cuts |
| Port power off for 5 seconds with a bright, dimmed and dark screen | B | awake after 9 of 9 cuts, the next click and press sent |
| Port power off for 5 seconds in the middle of a cover | A, B | 3 of 3 each: the whole cover again |
| Display put to sleep or reset by a command | bench B¹ | started again once after 10 of 10, the session was kept. The colours read back had the same shares as before |
| Display put to sleep by a command on a dark screen | B | started again with the light off, the next press lights it |
| 12 clicks and a press during such a start | bench B¹ | 8 of 8 times all sent in their order |
| Status of the display, read between drawings | bench B¹ | 1,042,500 answers, none wrong |
| No music | A, B | dims after 40 seconds, dark with the power LED off after four minutes |
| Dark screen | B | the first turn and the first press only wake it, the next ones count. A second press counts at once, also after a slip of the ring |
| Restart of the Pi | A | the panel returns by itself, dimmed, and goes dark later |
| Watchdog | bench A | a build that hangs on demand restarted by itself after 5 seconds and took the next status |

¹ Before the last changes of the rule for the dark screen and of the longest pause between
two looks at the display.

After a power cut the first start of the display failed in some hours and not in others.
With the start-up of `e674146` 17 of 17 cuts of 4 to 5 seconds that hit a lit screen left
it black in the evening, later 1 of 4, and none of 11 in a bench build of B. So nobody has
seen yet how B recovers from a start that really failed.

### Simulated

- The whole program with the USB driver of the core, 150 hours of random playback with
  363 connection losses: all 25,873 clicks and 1,405 presses had the right effect once.
  Firmware B, 24 hours with 62 losses: 3,504 clicks and 178 presses, all right.
- Firmware B, clicks in random directions while the program draws up to ten times slower:
  14,400 of 14,400 in their order. A lost clicks in 438 of 720 turns.
- Firmware B with a display that fails up to nine starts or loses its state later: it
  comes on, and every pixel is right. One wrong answer of the display has no effect. If
  all its answers are wrong, a working screen blinks once in five minutes.
- Recordings of real turns replayed: 402 of 402 clicks counted, `e674146` counts 197.

### Open, for a person at the panel

- Read the revision printed on the board.
- Look at all Polish letters, long labels, the colours and the orientation of the
  reference cover, the note tile, the ring on pause and at a new track, and the art 2.2
  seconds after a turn. A person has seen both waiting texts, “Czekam na Pi” on a bench
  build of 2026-12-23 and “Przyłóż kartę” on B.
- Pull the cable five times with the screen lit. Switch the player off and on.
- Turn, press and hold the knob with this firmware, also on the dark screen.
- Look at the dark panel in a dark room, with the LED of the battery charger.
- Compare title, artist and album with MPD.

The reader was not connected during these checks. Those with cards are in the bench record
of tapofon-pi5.

## 2026-12-24: swipes

- The same board and tools. The player ran the program of the tapofon-pi5 branch
  `swipe-between-tracks` and played music.
- Firmware C: the source of `b648621`, application SHA-256
  `cf8eed8e722fc4d8d9bfa372590975e5be541f0c517d909a400bad759f24c219`. Written over USB and
  compared with the chip. The bootloader and the partition table stayed the same.
- Bench builds C1 and C2 send the readings of the touch controller. C1 had neither the rule
  for the middle of the screen nor the one for quick strokes, C2 had the first of them. The
  bench build of C holds the data line itself after a missing acknowledge and lets go when
  the reset pin of the controller goes low.

### On the device, by hand

| Check | Firmware | Result |
|---|---|---|
| Touch controller | C1, C2 | answers as CST816D, 109,446 readings without a miss, 1.4 ms at most |
| Strokes across the screen | C1 | 12 of 12, each changed the track once in the right direction. The new title came after 0.2 to 0.9 seconds |
| Strokes across the screen | C2 | 5 of 6. The missing one was 18 pixels long and gone after 30 ms |
| Flicks as short and quick as possible | C2 | 3 of 16 |
| Taps | C2 | 10 of 10 were no swipe |
| Turns with fingers on the glass, up to 27 mm along the edge | C2 | no swipe |
| Press | C2 | 2 of 2 toggled pause |
| Swipes in everyday use, out of a pause | C | two tracks forward and one back, seen in the log of the player |
| Data line held low | bench C | 8 of 8 transfers ended after 21 ms, and the touch worked 0.2 seconds later |
| The same without the guard | bench C | the panel stood still for 5 seconds in the I2C driver, then the watchdog restarted it |

### Recordings replayed

The readings of C1 and C2 through the rules of C: all 18 strokes, 6 of the 16 flicks, none of
the taps and turns. Of the other flicks the controller reported a single place. In a second
look 19 recorded strokes were slowed down: 6 counted at 0.7 seconds and 3 at 0.9.

### Simulated

The firmware with a model of the finger, the controller and the loop, 600 series of three
strokes for each pause between them. "Early" is a button that closes up to 60 ms after the
landing, as in a stroke with a firm finger. C is the firmware above. D is the same with an
early press that waits for the stroke (`EarlyMs`), and it has not run on a panel yet.

| Check | C | D |
|---|---|---|
| Strokes of 11 to 22 mm, button closes early | 12 to 28% change the track, most others pause | 96 to 98% change the track |
| The same, button closes later | 93 to 97% | 99% or more |
| Press whose finger slides by 6 mm, 8 mm and 10 mm | 9%, 39% and 46% change the track | 11%, 43% and 52% |
| Dark screen, seven kinds of touches | nothing sent | nothing sent |

The recordings give the same swipes with C and with D.

### Not shown

- That the controller itself lets go of the data line in its reset. If it did not, the
  watchdog would restart the panel after five seconds, as without the guard.

### Known limits

- Several quick swipes on a dark screen count as one movement. They only wake it, until the
  finger rests for 0.3 seconds.
- If the finger stays on the glass after a swipe, a press counts only two seconds after the
  touch began.
- If the touch controller stops answering, the panel tries again after longer and longer
  pauses, at most five minutes. The knob works all the time.

### Open, for a person at the panel

- Swipe with firmware C on a dimmed and on a dark screen, on the first and on the last
  track.
- Swipe about ten times so firmly that the button clicks, with C and with D. Then press about
  ten times: the pause must feel as quick as before.
- Press with the hand coming from the side, and with two fingers.
- See whether the dark screen lights up by itself during a night.

## Before an update of the ESP32 core

`scripts/build` pins core 3.3.2. These points speak for a newer one or need a new look with it.

- With cores up to 3.3.8 USB can stop sending for good after long use, see
  [arduino-esp32 #12606](https://github.com/espressif/arduino-esp32/pull/12606). It has not
  been seen on the panel. The screen would go on showing the title and the time, but turns,
  presses and swipes would do nothing until the cable is pulled. The firmware starts a waiting
  transfer again after 20 ms. Whether that covers this fault is not known.
- The I2C driver of 3.3.2 can wait without an end after a missing acknowledge. 3.3.4 limits the
  wait. The reset of the touch controller after 20 ms in `src/board/glass.hpp` is then only a
  second safety.
- Keep the rule that ignores USB losses shorter than a second until the core contains
  [ESP-IDF 3c68628](https://github.com/espressif/esp-idf/commit/3c68628dcb), which stops false
  losses.
- Repeat the checks of USB, covers, knob and touch, and compare the compiler warnings with the
  list in the [README](../README.md).
