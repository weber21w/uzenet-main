# Tower of Rubble UzeNet profile

`TOWRUBEX` uses the compact trusted-player TCP profile documented by the
matching `uzenet-room/COMPACT_GAME_PROTOCOL.md`.

- The game probes for an externally armed RSVP during its intro/title flow.
- `JOIN ANY` joins an eligible room for `TOWRUB00` or creates a two-player
  room.
- The server synchronizes rules, match length, and the initial random seed.
- Local input is applied immediately and transmitted only when it changes.
- Remote input is consumed asynchronously; gameplay never waits for a network
  frame.
- The client stores one most-recent remote pad value per server slot, so
  externally arranged 3-4 player RSVPs remain distinct instead of sharing one
  remote input.
- Each client may kill only its local player. A remote player enters the death
  state only after its owning client sends `PLAYER_DIED`.
- After match victory, both clients return to the same room setup for a
  rematch. Leaving the room returns to the title.

The AVR client has no UDP state machine, packet history, lockstep buffer,
player-name table, chat parser, or sidecar framing. Credentials are read
directly from EEPROM only during the boot/title connection. They are not copied
to a persistent SPI-RAM credential cache. Only a 64-byte SPI-RAM transmit spill
buffer is reserved for outgoing AT/protocol bursts.

## Client diagnostics

The title UzeNet menu distinguishes the passive boot/title RSVP probe from an
explicit `JOIN ANY` request. A passive probe that finds no externally arranged
RSVP returns to idle so the player can still choose `JOIN ANY`. A failed
`JOIN ANY` request is reported as `ERROR 5` (`UN_ERROR_NO_ROOM`) and remains on
screen with the UzeNet state-machine step until the player presses a button.
Other setup failures use the existing error numbers: `1` no ESP response, `2`
TCP/connect failure, `3` server/protocol failure, and `4` transmit overflow.

## Pass 59 client break-in behavior

The asynchronous EX client may receive an externally arranged RSVP after the user
has already left the title prompt. A shared break-in hook now checks for a room
from title, local setup, the UzeNet top menu, and active local gameplay. When it
finds one, the game draws a small bordered `JOINED UZENET RSVP` modal before
entering the normal room setup flow.

The title attract mode is intentionally local-only. After three complete title
song loops without controller input, the game backs up the current local
slot/rule setup, runs a four-AI demonstration round, then restores that setup
when a button is pressed or when all demo bots die. The attract round skips
high-score and match-victory screens so it can return directly to the title.

## ESP8266 startup policy

For normal UzeNet entry, the AVR client resets the ESP8266, assumes the agreed
9600 baud reset state, waits only a bounded AP-join window, then verifies
readiness at the server/protocol level. It does not keep a flash-resident parser
for `WIFI GOT IP` or other detailed ESP phrases. A server-level readiness probe
is preferable: if the expected server response arrives, Wi-Fi, IP, TCP, and
protocol password setup all worked. If it does not, the client reports the
coarse step/error number; a separate debug build can inspect raw ESP text when
needed.

A no-reset handoff is still possible for a dedicated lobby-to-game path, but it
requires both ROMs to leave the ESP in a known state. If the old ROM leaves the
module in transparent TCP mode, ordinary `AT` setup text from the new ROM would
be forwarded to the server as payload. That path should therefore be treated as
an explicit optimized handoff, not the default startup path.
