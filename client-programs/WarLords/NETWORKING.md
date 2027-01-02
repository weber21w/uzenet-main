# Four-player UzeNet

WarLords uses the custom firmware's four-seat, zero-window profile 6 and reliable
out-of-band messages on channel 82. Room identity is `WARLORD2`; a compatibility
fingerprint separates incompatible game builds. Arena selection derives a
different Room compatibility value; the state header also includes the arena.
Cross-arena capsules are rejected before applying damage or ball updates. A console joins with one or two
local seats. The room starts when four seats are occupied. Both controller ports
support joypads and SNES mice. Network play requires SPI RAM and an SD card.

## Ball authority

Each ball has its own owner and monotonically advancing handoff epoch. The
predicted next defender becomes its owner. Prediction considers the selected arena's shield segments, remaining fort bricks and exposed lords. A change in velocity or fort
damage invalidates the prediction; clock-history scans and trajectory forecasts share a budget of one expensive
operation per field, with at most 16 historical positions scanned at once. Clock measurements accept round trips up to 240 fields;
reachability includes the full measured uncertainty rather than assuming symmetric
latency.
An imminent-contact guard catches paths that reach a defender before the forecast.

The old owner retains an immutable handoff until all four seats acknowledge the
new epoch. The new owner resolves its own shield and fort contacts. Other consoles
extrapolate the flight for display, holding at unresolved shield/fort contacts.
They accept corrections to remote flights, but obsolete epochs cannot overwrite
a save made by the current owner. Packet reordering can temporarily deliver a new
owner's state before its handoff; that state waits for the missing handoff.

Local controllers update every field without waiting for a network response.
Remote shield positions interpolate at the same four-step speed cap. Delayed
handoffs use a 512-field shield history and an echo-derived clock mapping. A short
incoming flight can only be saved if the shield was close enough at its original
handoff time: allowed movement is four steps per travel field, with two fields of
grace and two extra position steps. The check intersects reachable positions
across the entire clock-offset uncertainty interval, including the initial shield
position when that interval extends before the match. Asymmetric delays therefore
cannot credit movement made while waiting for a handoff. Flights at least 36 fields long have enough
travel time to traverse the entire shield path. Unknown clock mappings hold an
approaching ball until the mapping is available; expired history cannot grant a
save. Large delays may therefore pause a ball near a defender, while the local
shield continues to respond. This is a distributed contact-authority protocol,
not full-world rollback.

## Shared fort state

The 152 original bricks occupy a 19-byte destruction mask. New damage is merged
with bitwise OR: old, duplicate or reordered updates cannot restore bricks. The
renderer consumes that same mask. Capsules send changed masks immediately,
periodic complete checkpoints, and complete nonempty masks alongside handoffs.
Dormant balls and unchanged zero masks need not consume every capsule.

Only a fort's local defender resolves damage to that fort and its lord. Its
elimination includes an immutable impact record. Seat zero coordinates bounded
revenge-ball allocation and the final result. It waits for all elimination records
before proposing a winner. Every seat must acknowledge the same complete final
damage checkpoint; newly arriving damage invalidates prior acknowledgements.
Once the checkpoint is agreed, each console seals one last capsule and keeps
receiving. A console leaves only after receiving the last capsule from every
seat and draining its own reliable queue. It continues receiving for three seconds
after its queue empties, so a lost final acknowledgement can be retransmitted. This prevents an early departure
from stranding another console's final message. New damage reopens transmission
and invalidates the completion acknowledgements.

## Scope and testing

`make check` exercises the production core, ownership state machine, adapter,
custom-firmware endpoint/reliable transport and boot helpers with address and
undefined-behavior sanitizers. `tests/check_four_emulators.py` runs four actual AVR
cartridges, alternating joypad and mouse packets, through the production firmware
endpoint with a delayed, lossy, duplicated and reordered authenticated local
carrier. It checks late handoffs, reachable/unreachable saves, monotonic fort
state, renderer convergence, local movement, stack headroom and missed fields.
The fixture supplies an already established UART connection; physical ESP/WiFi,
public Room service and four physical boards remain hardware acceptance work.

There is no late joining, host migration or recovery after a player disconnects.
An aborted or disconnected match returns to the title. After a completed online
match, join another room for the next round. The protocol assumes cooperative
clients; authenticated transport does not certify game physics against cheating.
