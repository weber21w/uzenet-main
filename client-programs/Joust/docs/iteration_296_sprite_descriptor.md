# Build 166 sprite descriptors in assembly

`tools/native_sprite_descriptor_avr.S` supplies the AVR lookup and its
20 flash descriptors. The last two descriptors follow numeric sprite ID
order, keeping the effect ID path linear. The caller still receives the
view base, bank, first tile and frame stride in AVR return registers.
`uzebox/joust_uzebox_assets.c` remains the portable reference and drops
out of the native build. The build 165 lookup is preserved in
`docs/reference/sprite_descriptor_build165.c.txt`. The build also drops
`joust_uzebox_input.c` and `joust_local_scores.c`, whose AVR routines were
already in assembly. This compile-list cleanup reproduced the tested
ROM and both offline program images byte for byte.

The CUEX fixture calls the lookup from both linked ROMs for all 256 input
bytes and compares the four returned bytes. All 20 valid IDs take fewer
cycles. The maximum measured time, including call and timing fixture
overhead, drops from 62 to 54 cycles. The production ROM saves 26 flash
bytes and leaves 918 free before the appended payload.

The single padded `default/JOUST78.UZE` retains its assets and audio.
The build preserves 60 Hz video, 62 RAM tiles and the 176-byte stack reserve.
Both Room peers need build 166. Published build remains 147.

See `default/native/iteration296-verification.json` for verification.
