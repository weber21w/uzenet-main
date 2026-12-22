# Joust online scores

The local HIGH SCORE screen displays only the score. Any button on either
controller returns to the title, including A and START. The online leaderboard
view currently has no menu entry; its implementation remains available for a
future access point. Background score submission is unchanged.

The retained online view uses LEFT/RIGHT to select difficulty and solo/two-player
boards, with B returning to the title.
Names are uppercase, eight characters, using existing font tiles. The ESP
caches eight entries; Joust borrows the sprite command pool only while this
screen is open. Leaving it completes the UART cancellation fence before
sprite storage is used by gameplay again.

Local games start the score connection in the background. Exhausting a
player's lives queues the final BCD score, multiplied by ten to restore the
omitted units digit. Re-entering starts another eligible run. Multiplayer
clients submit only their own seat; two couch players share the signed-in
console account. If simultaneous local deaths outpace the one pending AVR
slot, the higher score is retained. Local EEPROM records remain available.

Development boards are 16..23: `(difficulty & 3) + (two-player ? 4 : 0) + 16`.
They are independent of development build numbers. Reserve boards 0..7 for
the eventual release so development scores do not populate release tables.

No score support, a missing connection or an unsupported firmware leaves local
play available. Submissions are best effort; Joust does not claim that a queue
acknowledgement has saved a score. The firmware exposes persistence status for
clients that want it. Existing lockstep gameplay and the kernel remain in use.

Protocol: [custom firmware scores](../../custom-firmware/SCORES.md).
Verification uses private Room, Identity, score sidecar and SQLite services;
`tools/check_joust_scores.py` exercises the actual ROM and ESP UART adapter.
No services or hardware are updated merely by building this feature.
