.section .progmem.data.nes_audio_waves,"a",@progbits
.balign 256
.global nes_audio_waves
nes_audio_waves:
.incbin "audio-waves.bin"

/* Free Mode 74 gap after the 159-byte row selector (0xD00..0xD9E).
 * Does not overlap the palette/restore list, game, tiles or either stack. */
.section .audio,"aw",@nobits
.global nes_audio
.type nes_audio,@object
.size nes_audio,97
nes_audio:
.space 97
