# Fujitzee compatibility client

This graphical Uzebox client targets the pinned FujiNet Fujitzee server
through UzeNet's local experimental tunnel-8 adapter. It requires a configured
UzeNet connection but no SPI RAM. It is published on uzenet.us.

Build on Linux/WSL:

```sh
make -C client-programs/fujinet-fujitzee/default
```

Output: `default/FUJITZEE.UZE`. The current build uses about 15.5 KB of flash and
3.1 KB static SRAM. It shares the existing UzenetRadio boot-link implementation
and UART-servicing PCM mixer (the PCM buffers remain silent);
UNTool owns firmware, Wi-Fi, certificates and saved TLS connection settings.

Select table and local seat, then A joins. Use distinct seats (0–3) when several
instances use the same UzeNet account. START toggles ready in the lobby. Left/right
selects a die, A toggles keep/reroll, B rolls, up/down selects a score category,
X scores, and SELECT leaves. Requests time out after five seconds; an error is
shown and START refreshes state. The client does not automatically retry a roll or
ready toggle after a timeout, because the upstream may already have applied it.

Mode 5 provides 40x28 full-color tiles without sprites. The original-inspired
layout includes a vertical dice panel, six player columns, totals and gold
selection highlights. Dice use original 24x24 artwork and text uses the Uzebox
6x8 font. This is an adaptation, not a pixel-identical copy of one platform.
Names are abbreviated in headers; YOU identifies the local player. Y pages
additional columns if a future server supplies more than six players.
The selected unused category displays its potential score in gold.

Complete replies replace the displayed state atomically; polling leaves the
scorecard visible and local controls remain responsive while replies arrive.

Validation: AVR build, two protocol clients against the real upstream server,
and CUzeboxEX-driven join, ready, keep selection, rolling, category selection,
scoring and leaving with the shipping ROM. Run
`python fujinet/integration/test_fujitzee_rom.py --emulator C:/path/cuzebox.exe`
against a fresh local Fujitzee server on port 8088. Screenshots are saved under
`build/fujinet/fujitzee/emulator/`. This test substitutes the Room login handshake.
Physical hardware and a complete match through authenticated Room
and an existing FujiNet client has **not** yet been verified.

See `../../fujinet/integration/ADAPTER.md` for local service setup and wire format.

Public release validation and limits: [release report](../../fujinet/PUBLISHED-20261024.md).
