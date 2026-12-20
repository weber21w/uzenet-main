from pathlib import Path
r=Path('/mnt/c/uzenet-master/client-programs/ColumnsUzenet')
p=r/'tools/check_network_avr.py';s=p.read_text().replace('range(2000)','range(3000)').replace("                        snap.pop('state')\n",'').replace("for name in snap:assert snap[name]==seen[i^1][owner][tick][name],", "for name in snap:\n                                if name=='state' and '10' in (snap[name],seen[i^1][owner][tick][name]):continue\n                                assert snap[name]==seen[i^1][owner][tick][name],");s=s.replace("    stacks=[a.command('STACK_PROBE') for a in apis]", "    assert all(a.memory('SRAM',symbols['network_done'],1)[0]==3 for a in apis)\n    assert apis[0].memory('SRAM',symbols['winner'],1)==apis[1].memory('SRAM',symbols['winner'],1)\n    stacks=[a.command('STACK_PROBE') for a in apis]");p.write_text(s)
p=r/'README.md';s=p.read_text().replace("4 KiB SRAM. It retains Columns' graphics, music, attacks, curses, pause and\nrematches.","4 KiB SRAM. It retains Columns' graphics, music, attacks and curses. Pause\nand rematches remain available in local VERSUS; network rounds use a shared\nstart barrier and a final-result handshake.")
start=s.index('shown before play;');end=s.index('Disconnect releases',start)
s=s[:start]+'''shown before play; both screens retain the same board order. Network play starts
automatically after the load barrier and player notice. Rotate/drop/attack controls
are unchanged, and local input takes effect immediately. START is ignored online;
START+SELECT disconnects during play or after the result. Re-enter UZENET to play
another round. SELECT cancels connection. Connection errors stop play and offer
START/SELECT to return to the title.
'''+s[end:]
start=s.index('Columns has shared cross-board');end=s.index('\nThe local `network_kernel',start)
s=s[:start]+'''Each console owns its local well and advances it immediately at 30 Hz, independent
of received inputs. The remote well replays recorded owner ticks, catching up by
up to two ticks per display update. Eight records travel per reliable message;
batching delays the remote display and attacks, never normal local input.

Garbage and curses have separate credit counters. Replaying an earned attack
credits the recipient; the recipient records the exact garbage amount and curse
accepted on its next local tick. Its peer verifies those credits and applies the
effect on that same recipient tick. Repeated curses retain separate credits.
Garbage is accepted in chunks of at most thirteen rows (a lethal full well).
Owner-specific gameplay RNG prevents asynchronous board order from changing
pieces or curses; cosmetic debris retains its separate RNG.

The first observed loss stops that owner, and both owners send final records.
The result waits for both finals and treats two independently recorded losses as
a draw. No input prediction, rollback, snapshots, EXCHANGE or REPLAY operation is
used. No game-state hash is exchanged; matching builds and deterministic playback
are required. The compatibility fingerprint rejects older lockstep builds.

The AVR buffers sixteen unsent ticks plus an uploading eight-tick packet. Sustained
transport congestion that exhausts this buffer ends the connection instead of
silently dropping input or freezing the well. Malformed messages, unearned effects,
sequence gaps, credit overflow and five seconds without peer progress also end the
connection. Tick counters wrap safely; duplicate batches do not replay attacks.
'''+s[end:]
start=s.index('The host tests exercise');end=s.index('These tests model',start)
s=s[:start]+'''The host tests exercise over 199,000 independently paced replay ticks, including
asymmetric delivery, duplicate batches, wraparound, unfunded effects, all six curse
types, repeated curses, and congestion. The actual firmware endpoint test covers
PA7 entry, matchmaking/load barrier, CHAT delivery, lost UART reply retry,
missing-entry timeout and peer disconnect.

The two-ROM AVR test compares owner and replica board state at matching owner ticks
under asymmetric radio stalls and a lost UART reply. An authored starting board
triggers real scoring/curse and garbage attacks. It checks local moveahead, final
results, UART overruns and stack headroom. The latest machine-readable report is
`default/network-test/results.json`.
The network build uses 58,684 flash bytes and 3,831 static SRAM bytes.
'''+s[end:];p.write_text(s)
