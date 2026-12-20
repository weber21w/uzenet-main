# Hardware acceptance check

Use the exact candidate ROM/hash supplied with the test request. Copy only
`MarbleMadness.uze` to the SD-card root. Use a Uzebox with 128 KiB SPI RAM,
Bootloader 5.0.06 or later, and a provisioned UART-v4 Uzenet module for online.

1. Cold boot. Confirm the three menu choices and readable get-ready/loading
   screens. Report any LOAD ERROR number and the point where it appears.
2. Choose 1 PLAYER. Check movement, A boost, music/effects, Start pause/resume,
   and that only blue's timer appears. Use Start+Select to return to the menu.
3. Choose 2 PLAYERS. Check that both controllers move their own marble, both
   timers work, and sound/video remain stable in a busy encounter.
4. Finish Practice, then press Start on results. Confirm Beginner loads with
   the carried scores and active seats. Continue the campaign if practical;
   report the course and situation for any flicker, slowdown or wrong behavior.
5. Choose UZENET on two systems running the same ROM. Check matching, independent
   control of blue/red, pause/resume and synchronized results. Press A to advance;
   both systems should resume the next course together after loading.
6. Cancel with Start+Select, select Uzenet again and confirm a fresh match.
   B should also cancel an unmatched connection or an online error screen.

Report: ROM hash, bootloader/module firmware versions, which checks passed,
any displayed error number, and the course/action where a problem occurred.
Emulator checks do not replace this physical SD/SPI/UART/audio/video check.
