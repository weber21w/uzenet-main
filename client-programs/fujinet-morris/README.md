# FujiNet Nine Men's Morris

A two-player Uzebox client and shared, authoritative HTTP service. Includes local practice, public-board hotseat play, three bot levels, controller/direct SNES mouse controls, a flashing white cursor, gold legal targets, and a bordered Back/Quit menu.

The service is usable by a future Atari/FujiNet client and the Uzebox UzeNet bridge at the same table. This directory includes the protocol and porting guide; it does not include an Atari executable or a public deployment.

## Play

Choose Practice, Hotseat, or Online. Practice defaults to P1 human/P2 bot. Bot Options lets you change either local seat, including watching two bots. Easy uses random legal actions; Normal values mills, threats, and captures; Hard additionally values mobility and evaluates which capture follows a mill. These are bounded heuristic opponents, not solved-game perfect play. Speed controls the delay between bot actions: Fast about 0.2 seconds, Normal 0.75 seconds, Slow 2 seconds. Online timing belongs to the server.

Each player has nine pieces. Alternate placing one piece on an empty point. Making three pieces along one printed board line forms a mill and earns one capture. Select an opposing piece outside a mill, unless every opposing piece is in a mill, in which case any may be taken. Two mills formed by one action still earn only one capture. Reopening and later reforming a mill earns another capture.

After all eighteen pieces have been placed, slide one piece along a line to the next point. A player reduced to exactly three pieces may fly to any empty point. Flying starts only after both reserves are empty. A player loses when reduced below three pieces or blocked from moving after placement. Captures during placement do not cause premature defeat while reserves remain.

Draws occur on the third exact occurrence of the same board and player to move, checked only after a complete turn, or after 100 consecutive sliding/flying turns without a capture (50 per player). Placement and capture reset the repetition history and quiet counter. There is no extra mill-cycling restriction. The rules follow the common flying/protected-mill variant described by [Morris's rule manual](https://www.nine-mens-morris.net/manual.html) and the [National Museum of Ireland's play sheet](https://www.museum.ie/getmedia/63903c58-0117-4b32-96e9-e1e8fd78e763/NMI_PastTimes_NineMensMorris_BW_FINAL.pdf); the draw limits and double-mill capture policy above define this implementation explicitly.

P1 is ivory and P2 blue. The sidebar shows the current action, turn, viewer, reserves, and pieces on the board. All board information is public, so hotseat needs no privacy curtain. P1 starts a fresh local game. Online rematches alternate the starter; both human seats must vote for a rematch, while bots need no vote.

## Controls

| Input | Action |
|---|---|
| D-pad | Move the flashing cursor between points in that direction |
| A / left mouse button | Pick an empty placement point, your moving piece, a destination, or a capture target |
| Start / click sidebar START | Confirm the selected action |
| B / right mouse button | Cancel the selection |
| Select / click MENU | Open Back/Quit |
| Menu A / left click | Choose Back or Quit |

For sliding/flying, first pick your piece, then a gold destination, then confirm. For a mill capture, select a gold enemy target and confirm. The current action changes to CAPTURE while removal is owed; the player keeps the turn until that capture completes. Gold marks legal targets; white blinks at about 5 Hz to keep the cursor distinct. Cyan marks the selected source.

Mouse polling follows UzeVBP directly, with conservative clock timing and both controller ports supported. Kernel mouse code is disabled. Original SNES/Hyperkin header and signed-motion decoding are tested; physical Hyperkin hardware has not been verified. This build has no music or sound effects.

Back preserves the current selection. The local game pauses while its menu is open; an online game continues and receives updated state. Quit sends LEAVE online. An uncertain mutation is never automatically resubmitted: use Start to refresh after an error and inspect the authoritative board before selecting another action.

## Build and verify

Requires the existing Uzebox kernel, UzeNet Radio support, AVR GCC, make, packrom, and Python. Pillow is required only to regenerate the original graphics or capture emulator screenshots.

```powershell
./build.ps1 -Python python
python -m unittest discover -s tests -v
python tests/test_rom.py
```

The Windows build helper uses the installed Atmel AVR toolchain and MSYS make. Override the Python, UzeboxRoot, and UzenetRoot parameters for another checkout. The native test compiler and optional emulator paths are currently Windows-specific in the test scripts.

Output: `default/FN_MORRI.UZE`; identity `FNMORRI1`, build 1. Mode 3, 256×224 logical display, 153 original tiles. Flash is about 26 KB, static SRAM 3,425 bytes of 4,096. Repetition history uses a bounded 101-entry packed buffer; native bot evaluation copies only the small board state, not the history.

Tests cover an independent coordinate oracle for all graph edges/mills, 2,500 C/Python legal-action comparisons, protection and all-in-mills exceptions, double mills/reforming, flying, blocked and material wins, exact repetition and quiet draws, six full mixed-level bot matches, strict packets, revisions and duplicate suppression, rematches, seat expiry, HTTP/UzeNet interoperability, both browser classification paths, installer collision guards, and raw mouse decoding. The emulator test drives a complete hotseat game and local bot game, selection/cancel/menu behavior, white cursor blinking, online human peers, Hard server bots, and lost-reply recovery. Screenshots and request traces are saved under `default/rom-test/`.

## Shared service and bridge

```powershell
python server/morris_service.py --bind 127.0.0.1 --port 8104
python server/install_uzenet.py --uzenet-root C:/uzenet-master --browser
```

The installer defaults to a dry run and writes `default/morris-integration.patch`. Add `--apply` only when installing into that checkout. It adds opt-in `--morris --morris-port 8104` sidecar dispatch, the `FNMORRI1: (20,12)` browser gateway entry, and both existing browser ROM classification paths. It does not restart services, publish a ROM, or change proxy/systemd configuration. Protocol/identity collisions are rejected.

There are eight independent two-seat tables. The first human is host. The host may reserve an open seat for a bot and choose its difficulty/speed while waiting; Start fills remaining open seats and starts. A second human joining an unreserved seat starts a human game automatically. Active games cannot accept replacement players. Leaving ends the game for the remaining human; an empty table resets. Sessions/seats expire after 180 seconds without activity. Each service tick advances at most one due bot, rotating tables.

No AppKey is needed to use the direct HTTP endpoint. Public FujiNet lobby registration is optional and requires a real allocated AppKey, public endpoint, and published client downloads. `server/lobby.example.json` deliberately has AppKey 0 and is rejected until configured. No registration is enabled by default. Existing public FujiNet services do not automatically gain this game: the supplied Morris service and bridge must be hosted first.

See [PROTOCOL.md](server/PROTOCOL.md) for the wire format and [ATARI_CLIENT.md](server/ATARI_CLIENT.md) for a future Atari client. Source is GPLv3, preserving the shared client framework's license. Nine Men's Morris is a traditional game; the board graphics here are original.
