# Working on Tapofon

Tapofon plays albums selected with NFC cards. The three repositories under
`sawicki-maciej` are `tapofon-pi5` (NixOS and Rust), `tapofon-paneld`
(knob firmware and USB protocol), and `tapofon-case` (enclosure and stands).

- Use English for code, comments, commits and documentation. Update the linked
  Polish README with changes to the English instructions. The display is Polish.
- Never commit household data, logs with identifiers, private keys, credentials,
  factory backups or build products. Use `nas.example`, `192.0.2.0/24`,
  `00:00:5E:00:53:xx` and conspicuously synthetic UIDs. Keep state off Git
  and out of the Nix store. Review staged files and run the secret scan.
- Keep commits small, with imperative subjects and a reason. Pin build inputs
  and Actions by version or digest and update pins independently. CI uses
  read-only permissions and produces artifacts with SHA-256 checksums.
- Obtain maintainer approval before changing the protocol, pin assignments,
  geometry, licensing, adding a new dependency licence, changing these rules,
  or publishing a release. Record unresolved gaps in issues.
- Record revision, tools, environment and results. Distinguish compilation,
  simulations and physical checks. The prototype is unverified on hardware.

## CrowPanel firmware

Run from the root with the pinned tools in the README.

```sh
bash scripts/test
bash scripts/build
```

- This repository owns PROTOCOL.md and protocol/. Start changes with the
  specification and positive and negative fixtures, then implement, test,
  version and release. The Pi pins the published revision.
- Keep music, card, network, volume policy and Bluetooth logic on the Pi.
  Leave radios off. Emit raw knob events. Bound serial work, drop entire
  malformed or oversized lines, tolerate unknown fields and recover after
  reconnect. Use fixed buffers and nonblocking output. Use wrap-safe timing,
  a watchdog and no delays in the main loop.
- Put pin assignments and display configuration under src/board. Keep UI text
  together. Update changed regions only. Avoid per-frame heap allocations.
  Debounce the button and keep interrupt handlers short and allocation-free.
- Use the repository clang-format style and enable warnings. Test the actual
  protocol, UI state and knob logic on the host without Arduino headers.
  Document vendor sources and licences. Build a merged image with its checksum
  in CI. Never automate a flash as part of a build.
- Confirm chip, board revision, port and flash capacity and verify a local
  factory backup before writing. Record date, revision, firmware commit and
  actual hardware results using the checklist in docs/.
