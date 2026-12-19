.section .progmem.data
.global default_theme, preview_header
default_theme:
    .incbin "../assets/UZENET.FNT"
preview_header:
    .incbin "../theme-editor/assets/preview-header.bin"
