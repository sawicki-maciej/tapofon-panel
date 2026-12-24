# Tapofon · CrowPanel firmware

[Polski](README.pl.md) · [Pi 5 player](https://github.com/sawicki-maciej/tapofon-pi5) · [Enclosure](https://github.com/sawicki-maciej/tapofon-case) · [USB protocol](PROTOCOL.md)

A round Polish display and push encoder for the Tapofon NFC album player.
One data-capable USB cable carries power and JSON Lines. The Pi handles audio.
Get one song playing from a card before adding the display.

**Tried on one board so far.** The [bench record](docs/bench.md) has the results and
what is still open. Check your [Elecrow 1.46-inch board](https://github.com/Elecrow-RD/CrowPanel-1.46inch-HMI-ESP32-Rotary-Display/tree/15e82932c6cdde86bcf4f4de24794c906158b353).
The vendor lists V1.0, V1.1 and V1.2 with software V1.0. Compare the PCB and the pins
of the [display and the knob](src/board/display.hpp) and of the
[touch controller](src/board/glass.hpp). This build targets ESP32-S3R8, ST77961
360×360, 16 MB flash, 8 MB OPI PSRAM and hardware USB CDC. Stop on any mismatch.
The data sheet of the display calls its controller JD9855. That is the same part,
ST77961 is the name in the LovyanGFX library.

## Get the firmware

In [Actions → Panel](https://github.com/sawicki-maciej/tapofon-panel/actions/workflows/test.yml),
choose the newest successful run on `main`. Download and unpack
`tapofon-panel-<commit>`. This needs a GitHub login. GitHub deletes the file after
14 days, then build from source or ask a maintainer to run the workflow again.
Firmware of `e674146` and older misses every second click and can start with a black
screen. Run the following in the extracted directory.
For a source build, use `dist/`. Keep the backup outside this directory.

```sh
shasum -a 256 -c SHA256SUMS  # or sha256sum -c SHA256SUMS
python3 -m venv "$HOME/.venvs/tapofon-flash"
source "$HOME/.venvs/tapofon-flash/bin/activate"
python -m pip install esptool==5.1.0
python -m serial.tools.list_ports -v
```

## Identify and back up the panel

Disconnect the panel from the Pi. Connect it directly to the computer's USB
data port. Close any serial monitor. Compare port lists before and after
connecting. Set the actual port below (macOS usually `/dev/cu.usbmodem…`).
If needed, hold BOOT, tap RESET and release BOOT, then identify the port again.

```sh
PORT=/dev/ttyACM0
python -m esptool --chip esp32s3 --port "$PORT" flash-id
```

Proceed **only** after confirming ESP32-S3 and 16 MB. Check that the port still
points to that board. Save a private factory backup and verify it against flash.

```sh
umask 077
BACKUP=$(mktemp -d "$HOME/tapofon-backup.XXXXXXXX")/factory.bin
echo "$BACKUP"
python -m esptool --chip esp32s3 --port "$PORT" --baud 460800 read-flash 0 0x1000000 "$BACKUP" &&
  test "$(wc -c < "$BACKUP")" -eq 16777216 &&
  python -m esptool --chip esp32s3 --port "$PORT" verify-flash 0 "$BACKUP" &&
  shasum -a 256 "$BACKUP" > "$BACKUP.sha256"
```

## Write the image

**This erases the entire flash, including the factory app and settings.**
Keep both backup files safe. Stop on any error or security warning. These
[esptool commands](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/basic-commands.html)
were run on one panel, with esptool 5.2.0 on the Pi. Only use the full merged image
at zero.
Try 115200 baud if the connection is unreliable.

```sh
shasum -a 256 -c "$BACKUP.sha256" && shasum -a 256 -c SHA256SUMS &&
  python -m esptool --chip esp32s3 --port "$PORT" --baud 460800 write-flash 0x0 tapofon-panel.merged.bin &&
  python -m esptool --chip esp32s3 --port "$PORT" verify-flash 0x0 tapofon-panel.merged.bin
```

Press RESET. Expect “Czekam na Pi”. For recovery on the **same board**, check
the stored checksum and repeat the write and verify commands with `"$BACKUP"`
as the input. Keep factory images private.

## Connect to the Pi

Move the cable to a Pi USB-A port. On the Pi compare `ls -l /dev/serial/by-id/`
and `ls -l /dev/serial/by-path/` before and after attaching. Use one stable link.
Only one process can own the port. Run as root on the Pi.

```sh
read -r -p 'Stable /dev/serial/... path: ' PORT
tapofon-setup panel "$PORT"
systemctl status tapofon-paneld
```

The service reconnects automatically. Run the [bench checklist](docs/bench.md).
With a v2 Pi, the ring shows track progress. The screen displays the cover,
title, artist, album, elapsed time, duration and queue position. Turning the
knob shows volume for 2.2 seconds. With no art, a note appears in its place.
A swipe across the middle of the screen changes the track: to the left the next
one, to the right the previous one. A slow one does not count, because a press
can drag the finger along.

While music plays the screen stays at full brightness. After 40 seconds without
music and without a hand on the panel it dims. After four minutes it goes dark,
together with the green power LED. A second green LED belongs to the battery
charger, and the firmware does not control it. Music, a touch, a turn or a press
lights the screen again. The first touch, turn or press on a dark screen only
wakes it and changes nothing else. After a restart of the panel or the Pi the
screen comes on dimmed.

The panel supports printable ASCII and all Polish letters. Long labels clip
at the edge. See the [library guide](https://github.com/sawicki-maciej/tapofon-pi5/blob/main/docs/library.md).

Either end can be upgraded first. A v1 Pi provides an ASCII title, playback
state and volume only. The new panel keeps accepting these messages while
asking for v2. A Pi that does not know swipes ignores them.

### Update the panel from the Pi

Later updates work without moving the cable. Keep the verified factory backup from the
first installation. Copy `tapofon-panel.merged.bin` and `SHA256SUMS` to `/root` on the Pi.
The service holds the port, so stop it first. Run as root on the Pi. Nix fetches esptool
in the version that was tried here.

```sh
cd /root && sha256sum -c SHA256SUMS
PORT=$(cat /var/lib/tapofon-local/panel)
esptool() { nix run github:NixOS/nixpkgs/d80303f81960ce9fb2a936d5346dc2d84b847b6f#esptool -- --chip esp32s3 --port "$PORT" "$@"; }
systemctl stop tapofon-paneld
esptool flash-id
```

Go on only if the checksum is right and the answer names an ESP32-S3 with 16 MB.

```sh
esptool --baud 460800 write-flash 0x0 tapofon-panel.merged.bin &&
  esptool verify-flash 0x0 tapofon-panel.merged.bin
```

If one of the two fails, repeat both. If both have succeeded, start the service again with
`systemctl start tapofon-paneld`.

Do not add `--after no-reset`. The panel then stays in the flashing helper with a dark
screen, although `tapofon-paneld` is active. With the service stopped,
`esptool --after hard-reset flash-id` starts the firmware again.

## Develop on Linux

Install Bash, curl, unzip, tar, GNU coreutils, g++, Python 3.12+ with venv,
ShellCheck and [Arduino CLI 1.3.1](https://github.com/arduino/arduino-cli/releases/tag/v1.3.1).
Allow about 8 GB for the isolated Arduino toolchain.

```sh
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r test/requirements.txt
bash scripts/test
bash scripts/build
```

Tests run the firmware parser, encoder and button logic with sanitizers plus
shared schema fixtures. The build downloads ESP32 core 3.3.2, ArduinoJson 7.4.2
and a checksum-pinned Elecrow LovyanGFX fork. It verifies both ESP image
digests, app partition, offsets and merged size. Neither script writes a board.
Two builds of one commit on the same type of processor give the same
`tapofon-panel.merged.bin`, so you can compare `SHA256SUMS` with the build of
GitHub Actions on x86-64. A build on ARM differs from it in 65 bytes: the digest
of the ELF file and the checksums that depend on it. The program is the same.
In a copy without Git set `SOURCE_DATE_EPOCH`, or the build stores the current time.

The pinned libraries give 39 compiler warnings, the files of this project none.
When you update a pin, compare: 38 missing initializers in the SDK headers
`gpspi_flash_ll.h` and `spimem_flash_ll.h`, and one deprecated call in
`Bus_RGB.cpp` of LovyanGFX.

See [NOTICE](NOTICE.md) and [MIT licence](LICENSE).
