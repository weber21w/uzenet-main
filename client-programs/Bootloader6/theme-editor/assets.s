.section .progmem.data
.global default_theme, preview_header
default_theme:
    .incbin "../assets/UZENET.FNT"
preview_header:
    .incbin "assets/preview-header.bin"

/* Keep the font bank after code so it cannot push the cycle-sensitive
 * vector RJMPs out of range. LPM can read it anywhere below 64 KiB. */
.section .text.fonts,"ax",@progbits
.global font_terminal, font_bold
font_terminal:
    .incbin "build/fonts.bin", 0, 760
font_bold:
    .incbin "build/fonts.bin", 760, 760
