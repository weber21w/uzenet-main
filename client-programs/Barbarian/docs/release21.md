# Barbarian build 21

Build 21 publishes the 30-second idle attract mode and the changes since build 20.
The title runs the retained demonstration AI after 1,500 idle simulation ticks.
Any input on either controller returns to the title and resets the wait.
Decapitation immediately sets the victim's health to zero and clears that
player's life gauge on the first following HUD draw.

This release also includes the hardware SPI correction (at least 18 clocks
between writes, 17 from write to read), explicit sequential RAM initialization,
HSYNC corrections, and clean return-to-title scene loading. Video and audio
interrupts continue during scene loads. B and Y are ordinary action buttons;
the boss and decapitation testing shortcuts are removed. The current edited
graphics, ending/menu work, gameplay/audio fixes and final assembly optimizations
are included. All current PNGs remain editable source inputs.

The ROM uses 61,432 / 61,440 flash bytes, 3,603 / 4,096 static SRAM bytes, and
130,986 / 131,072 reserved SPI RAM bytes. The simulation is nominally 50 Hz;
a 20 ms deadline for every fresh drawing is still unfinished.

The exact ROM's native attract check measures 1,500 ticks / 1,801 video fields
(29.989 seconds), exercises twenty controller exit cases, normal game entry,
controls, pause exclusion and demo round return, with no audio underruns or
raster misses. Compared with the fully checked preceding attract/health ROM,
only eight program bytes change for the longer delay; appended assets are
identical. Its frozen gameplay, fatal-health/HUD, online, SPI and sync evidence
is included with its original ROM hash, separately from the current-ROM check.
The source archive contains both validation scopes and the comparison baseline.

Save `BARBARIN.UZE` in the SD root. Requires an SD card and 128 KiB SPI RAM.
Both online players must use the same ROM. Start opens Back/Quit;
Start+Select joins/leaves UzeNet. Menus use B to confirm and Y to return.

[ROM](https://uzenet.us/api/roms/29/download) ·
[Source](https://uzenet.us/try/barbarian-source-build21.zip)
