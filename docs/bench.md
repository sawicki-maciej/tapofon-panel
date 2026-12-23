# Panel bench record

Record date, Git commit, board revision, flash size, host version and pass/fail.
Omit serial numbers, addresses and backups. All physical checks are pending.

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
- [ ] Disconnect USB during playback. Cards should keep working. Reconnect in the
      same socket and check `journalctl -b -u tapofon-paneld` privately.
- [ ] With the screen lit, cut the USB power for five seconds, five times. The picture
      must return every time. A working knob does not prove a working screen.
- [ ] Stop the music and leave the knob alone. The screen dims after 40 seconds and goes
      dark after four minutes, with the power LED off. Look at it in a dark room.
- [ ] Turn the knob on the dark screen. It lights up and the volume stays as it was. The
      next turn counts. Do the same with a press on the dark screen: playback stays as it
      was until the next press. Music started by a card lights the screen too.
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
