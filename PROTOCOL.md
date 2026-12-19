# Tapofon USB protocol v1

This repository owns the wire format. Both endpoints test the examples in
[protocol](protocol/). The host pins a snapshot by commit. Compatible optional
fields can be added here first. A breaking change requires a new protocol
version and a coordinated upgrade. There is no handshake in v1.

## Framing

One UTF-8 JSON object per line on USB CDC (nominal 115200 baud, 8N1).
Use LF. A preceding CR is accepted and counts toward the limit. The limit
excludes LF. Keys are unique. Use decimal integers without fractional parts
or exponents. Send compact JSON and keep nesting at most four levels.
Ignore unknown fields. Drop malformed, incomplete or oversized records in
full, resume at the next LF and never echo, acknowledge or retry bad input.
A transport reset discards any partial line. Debug output belongs off this port.

## Knob to Pi

At most 128 bytes. Exactly one of the following known fields is allowed.

```jsonl
{"step":1}
{"step":-1}
{"click":true}
```

A detent sends integer +1 (clockwise) or -1. A debounced press sends boolean
true once. The Pi combines steps and click parity in each read. It limits a
batch to ten steps in either direction and changes MPD software volume by
two points per step, clamped to 0–65%. A click toggles play and pause.
A stopped queue stays stopped. The speaker has its own volume control.

## Pi to display

At most 383 bytes. All three fields are required.

```jsonl
{"state":"play","volume":27,"title":"02.flac"}
{"state":"pause","volume":25,"title":"A song"}
{"state":"stop","volume":25,"title":""}
```

- `state` is one of the three exact strings above. Offline is a local UI state.
- `volume` reports actual MPD software volume as an integer from 0 to 100.
- `title` contains 0–70 printable ASCII characters after decoding JSON escapes.
  The Pi folds Polish letters and dashes, substitutes spaces for unsupported
  characters and falls back to the file name. The display clips to pixel width.

The Pi sends a snapshot on opening the port, after effective input and every
~850 ms while idle. External MPD changes appear on the next poll. No valid
snapshot for 5 seconds returns the panel to “Czekam na Pi”. The next good
snapshot restores it. A USB disconnect restarts the independent Pi service
through systemd. The display starts in waiting mode on reset. Events are
best effort and are never queued for replay after reconnect.

## Compatibility with the prototype

The prototype accepted unknown states, partial snapshots and clipped volumes.
A click used CRLF while steps used LF. The Pi could parse a truncated event
or a valid command next to an invalid second command. Version 1 keeps the
three original events and complete snapshots, accepts CRLF and rejects those
ambiguous records. Both directions use the same fixtures in CI.
