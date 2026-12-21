# Development build 19

Start opens BACK/QUIT during play. Up/Down selects; B or Start confirms; Y
returns to play. Back restores the exact frozen battle and preserves camera,
background and permanent blood. Confirmation waits for button release before
combat resumes. Either player can pause local versus; the opener controls the
menu. UzeNet synchronizes pause, selection, Back and Quit through canonical
input, rollback and checksums. Music continues during pause and network exit.

The release also includes the redesigned original-art title and complete menu
banner, removal of the unused high-score table, and the game-local eight-bit
controller kernel. B is the original fire button and menu confirmation. Y is
menu back/cancel and the offline controller-1 decapitation test shortcut.
Start+Select joins/leaves UzeNet. A, X and shoulders are unused. Original combat
rules are unchanged. Editable PNGs remain the background build inputs.

The exact ROM passes 113 gameplay/render fixtures, both endings and menu
restarts, all 24 complete effect waveforms through both playback lanes,
13,312 linked pause cases, 1,024 CRC cases, 512 snapshot transfers and 864 mixer
cases. Two consoles pass five settled checks over 320 updates plus synchronized
Back/Quit, with zero music underruns. Local pause reports zero raster misses.
Validation is under `release-validation/build19` in the source ZIP.

Flash uses 61,354 / 61,440 bytes; static SRAM uses 3,621 / 4,096. The full native
gameplay/menu run leaves 169 stack bytes untouched. SPI reservations are
130,928 / 131,072 bytes, leaving 144 bytes across gaps. The shared font/text
uses 487 resident SPI bytes; the music control ring remains 1 KiB. Neither
pause nor menu rendering needs another framebuffer or SD access. The packed
graphics, poses, animation programs, effects and music remain identical to the
preceding local title build, apart from the added menu pool.

Steady 50 fresh images per second remains unfinished. Physical hardware,
Internet jitter/loss and a full natural match playthrough remain unverified;
intermittent connection-ticket timeouts are not claimed resolved.

Install as `BARBARIA.UZE` in the SD root with 128 KiB SPI RAM. Both online
players must use the same ROM.

[ROM](https://uzenet.us/api/roms/29/download) ·
[Source](https://uzenet.us/try/barbarian-source-build19.zip)

ROM SHA256: `570b9cac5b085b64e376f1834fef6b502900839ab42c67c9587ea4d4ca701fac`.
