# Ready lobby with CPU slots (profile 10)

This opt-in profile combines width flags `0x30`: START uses one local human,
four available seats, and 1–4 input bytes per human. The width byte is
`0x30 | input_bytes` (add `0x40` for deferred exchanges); existing
MegaBomber keeps `0x31`/`0x71`. All participants must request the same width.
It does not change profiles 6–9. Every participant must use the new firmware
or browser endpoint and a Room server supporting profile 10.

START returns explicit WAIT even when deferred mode is requested (and when
`UM_DEFER` is set, holds transient `UE_NOT_READY` link bring-up internally for
up to 30 s while `UM_STATUS_TEXT` reports `CONNECTING...`). Before play,
LOBBY (opcode 24) returns `[active, 0, phase, ready, epoch_lo, epoch_hi, local]`
(9 payload bytes, 10 including `UM_REPLY`) while `phase == 0`. Action 0 polls;
action 2 votes ready for the supplied epoch. Phase 0 is the lobby; phase 2 is
frozen lockstep. There is no host-only start command. When `phase == 2` and
service setup is complete, LOBBY starts gameplay automatically (`running = 1`,
priming neutral delay frames) and appends the 4-byte match seed
(`[..., local, seed[0..3]]`, 13 payload bytes / 14 including `UM_REPLY`), so
games can enter `UM_BARRIER`/`UM_EXCHANGE` directly without a separate `UM_POLL`
round-trip. Name queries are available before START completes. Metadata
refreshes during initial setup because name delivery and roster packets can
arrive out of order.

Binding a new human increments the epoch and clears all ready votes. The
server accepts votes only when all claimed seats have bound and the epoch
matches. The last human's vote freezes the roster. Stale votes return the
current roster without readying anyone. Once frozen, new arrivals are matched
into another room, not admitted to the running match. Active disconnects end
the session. CPU replacement at round boundaries remains unimplemented.

POLL remains accepted after freezing (idempotent when LOBBY already started
gameplay). Input delay, pacing, checksums and barriers
include only human-owned seats. EXCHANGE returns four slots of the requested byte width;
CPU slots contain neutral placeholders and the game runs deterministic AI
locally. No CPU input is invented or retained in relay history. This profile
supports four-slot lockstep games with 1, 2, 3 or 4 bytes per player.
The game runs CPU logic; firmware returns neutral bytes for CPU slots.

Input history reserves 16 bytes per frame. Widths 1–2 retain the existing
two-byte seat stride and 48-byte input packets. Widths 3–4 use a four-byte
seat stride and 56-byte input packets (unused bytes must be zero). Control
packets remain 48 bytes and OOB remains unchanged. Wide input redundancy
is not enabled; retained relay history still supplies retry/recovery.
Existing protocol selections remain accepted for installed games.

`tests/test_readystart_e2e.py N WIDTH` exercises real TLS/UDP Room and the actual
endpoint with N=1..4, names before play, stale votes, unanimous readiness,
CPU placeholders and gameplay input exchange. Legacy snapshot lobby tests
remain separate. Hardware/whole-game determinism needs its own validation.
