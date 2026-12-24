# Tapofon USB protocol v2

The panel owns [the schemas and examples](protocol/). The Pi pins the matching
revision. USB CDC uses compact UTF-8 JSON Lines at nominal 115200 baud, 8N1.
Use LF. A preceding CR counts toward the byte limit. LF does not. Use unique
keys, decimal integers and at most four levels of nesting. Ignore unknown
fields. Drop an entire invalid or oversized line and reset framing on disconnect.
Never log on the wire.

## Negotiation and input

The Pi opens in v1. A v2 panel sends `{"panel":2}` on connection and repeats
about once a second until it receives a v2 snapshot. This is safe with a v1 Pi
which ignores that request. A v2 Pi keeps sending v1 to older panels.
Losing the connection resets negotiation. The panel ignores a loss shorter than
a second, because its USB driver reports some that never happened. After five
seconds without valid status the panel clears the display and returns to
“Czekam na Pi”.

Panel to Pi records are at most 128 bytes. Each carries exactly one action.
Clockwise is `{"step":1}`, counterclockwise is `{"step":-1}` and a debounced
press is `{"click":true}`. A swipe over the glass is `{"swipe":-1}` to the left
and `{"swipe":1}` to the right. A Pi that does not know this record drops it.
Input is best effort, never replayed. The first turn, press or touch on a dark
screen only wakes it and is not sent. The Pi owns volume and playback policy.
Cover requests are described below.

## Status

The Pi sends status at open, on negotiation, on effective user input and about
every 850 ms otherwise. Status is independent of thumbnail delivery.

- v1 allows 383 bytes. It requires state (play, pause or stop), volume
  (0–100) and title (0–70 printable ASCII characters). Fold Polish letters.
  Example `{"state":"play","volume":27,"title":"02.flac"}`.
- v2 allows 1023 bytes. It requires v=2 and every field shown below.
  Text fields allow 0–70 characters each, printable ASCII and precomposed
  Polish letters. Title falls back to the file name. Empty artist or album
  means unknown. Elapsed and duration are seconds, track is the one-based
  queue position and count the queue length. These are unsigned 32-bit
  values. Zero duration means unknown, zero track means no current item.

```json
{"v":2,"state":"play","volume":25,"title":"W górę","artist":"Łódź","album":"Próba","elapsed":4,"duration":20,"track":1,"count":2,"art":""}
```

## Thumbnail flow control

An empty art string clears the image. Otherwise art is the lowercase eight-digit
CRC-32 (IEEE) of a 128 × 128 RGB565 image, two bytes per pixel, most significant
byte first, in raster order. Use it for transfer integrity and cache identity.
While decoding a new track the Pi can send status without art. The decoder
never runs on the input thread.

The panel asks for the first missing row with `{"cover":"1234abcd","row":0}`.
The Pi returns up to four successive lines starting there, each with the same
cover identifier, a row number (0–127) and rgb (512 lowercase hex digits).
A request for an unavailable identifier has no effect. See the [complete row
example](protocol/row.valid.jsonl).

Accept only the expected next row of the currently announced image. Request
the next group after receiving the previous group, retry the missing suffix
after a timeout, and restart at zero on CRC mismatch. Display only a complete
verified image. Cover lines never extend the status timeout. Cancel on a
different identifier, stop or disconnect. A lost row must not affect audio,
knob input or the progress ring.
