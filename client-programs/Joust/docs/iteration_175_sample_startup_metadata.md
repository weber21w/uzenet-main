# Iteration 175: sample startup metadata

The public web emulator reproduced NO SAMPLE AUDIO with build 45 even with
SPI RAM enabled. Its loader status was 2: resident SD initialization failed,
before the RAM probe, root lookup or sample copy. The pack was already appended
at offset 61,952 and matched the original 123,804-byte file exactly.

Add spiram=2 and sd=fast to gameinfo.properties. These are standard UZE header
hints (bytes 0x199=2 and 0x19a=3). The fast SD model permits Bootloader 5's
bounded initialization loop to complete. The hint affects emulator timing;
it does not change the hardware loader, kernel, firmware or mixer.

Build 46 application bytes differ from build 45 in exactly one byte: the
network compatibility ID changes 45 to 46. Program size remains 57,198 bytes,
49 RAM tiles, 242 stack bytes. The complete appended sound pack is unchanged.

The new tools/check_web_sample_audio.cjs tests a fresh profile against the
actual public web emulator, using only the distributed JOUST78.UZE. Default
SpiRamPagesMode=0, SdTimingPreset=4 and ResidentBootloader=1 are preserved.
It verifies header hints, pack location/length, full loaded-ROM SHA-256,
backend=1, status=0, no SFX sidecar and no browser errors. No firmware,
WASM, website or production service changes are needed.

Published and downloaded from https://uzenet.us/api/roms/22/download; SHA-256 matches the tested single-file image. Build 45 is retained in release history.
