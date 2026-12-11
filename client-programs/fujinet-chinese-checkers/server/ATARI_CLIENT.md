# Atari 800 / FujiNet client

The server owns seating, turns and validation. A future Atari client can join the
same tables as Uzebox without reproducing UzeNet Room or ESP commands.

1. Open the configured service's `/session` URL through FujiNet N: HTTP and read
   the 32 ASCII token characters. Keep this token for the session.
2. Construct the fixed 130-byte protocol-13 STATE request, with slot 0 and a
   zero-based table number. Encode it as 260 hexadecimal characters.
3. GET `/request?session=TOKEN&data=HEX`. Read the 8-byte header, verify protocol,
   sequence, slot, status and length, then read exactly 144 state bytes.
4. Draw the board using `geometry.json`; hole IDs have no Uzebox tile dependency.
   Board plus packet buffers use only hundreds of bytes. Atari graphics can use
   a different scale, custom display list, or optional scroll/zoom.
5. Keep a local draft path of at most 121 hole IDs. Undo edits only the draft.
   Commit with MOVE, the observed revision and the complete path.
6. As host in WAIT, optionally send CONFIG (operation 6) with a three-byte
   bot color mask/level/speed payload. Send FILL_START (operation 7) to fill empty
   seats with bots and start. Observe state bytes 135–138 for settings and host.
   Human-ready masks exclude bots, and all bot turns run on the service.
7. If delivery is uncertain, poll STATE; do not blindly resubmit a new move.
   Poll every few seconds while waiting. Use READY after WON and LEAVE on exit.

HTTP is ordinary GET with binary response data. No JSON parser, card graphics,
Uzebox-specific adapter, or FujiNet lobby AppKey is needed for direct play.
The 260-character encoded payload plus token and URL must be supported by the
client's N: open routine; build URLs in RAM rather than short BASIC string buffers.
FujiNet firmware behavior and real Atari N: I/O still need hardware validation.
Lobby discovery/autolaunch can be added after obtaining an AppKey and publishing
real client downloads. This document is a porting contract, not an Atari ROM.
