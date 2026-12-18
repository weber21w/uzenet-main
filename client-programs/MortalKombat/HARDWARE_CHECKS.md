# Physical two-unit verification

The user will run these checks. No physical units were connected to this
development session. Emulator results do not substitute for this checklist.

Use `build/actors/MORTALK1.UZE`, the build listed as the current candidate in `HANDOFF_LINUX.md`.
Record its SHA-256, both board revisions, firmware versions and network route.
Copy only `MORTALK1.UZE` to each SD card. Its padded firmware and concatenated
asset payload are embedded in that one file; no separate runtime data files
are required.

## Local controls and drawing

- Start local two-player play. Move and confirm both selections independently;
  both fighters should remain visible while either selection is pending.
- Inspect the ladder text and the stone frame, especially the bottom border.
- Play a full round in each arena. Watch for black flashes, missing fighters,
  corrupted tiles, clipped sprites and audio breaks while both players move.
- Try both player slots and facings for grounded/airborne hits, blocks, throws,
  projectiles, freeze, spear, slide and torpedo. Check damage continues during
  victim recovery and only one round result is awarded.
- Verify a new round clears pending damage. Check FINISH, rematch, endurance
  entry and return to the menus.

- Arcade mode: fight several ordinary CPU opponents, then Goro and Shang Tsung.
- Do every fighter's shot and rush up close, at mid range and from across the
  screen, against standing, ducking, blocking and jumping opponents. Include
  Sonya's square wave and leg grab, and Liu Kang's flying kick.
- Uppercut each of the seven fighters and listen for the scream.
- With two pads, punch at the same moment several times: only one blow may land.
- Listen for combat sounds that are cut off too early. Only one plays at a time,
  as on the Genesis; music and the announcer should carry on.

## Uzenet

- Connect unit A first, then B. Verify visible waiting/selection feedback and
  independent character confirmation. Neither screen should flicker or begin
  an unexplained match while its player is still choosing.
- Play several full rounds with simultaneous movement and attacks. Compare
  health, positions, fighters and round results on both units.
- Check sound requests are neither repeated nor lost during corrections.
- Test rematch and cancel from selection. Disconnect one unit during selection
  and during a match; verify the remaining unit offers a clear recovery path.
- Repeat after swapping which physical unit connects first and, if available,
  with both direct and relay networking.

Record the first input sequence and approximate time for any discrepancy,
which screen showed it, and whether it occurred locally or only over Uzenet.
Mark checks as passed only after observing them on both physical units.
