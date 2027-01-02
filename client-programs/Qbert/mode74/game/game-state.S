/* The complete canonical game is preserved in SPI RAM before its middle
 * 1024 bytes are used by the second Mode 74 tile bank during display. */
.section .game_state,"aw",@nobits
.global qbert
.type qbert,@object
.size qbert,1377
qbert:
.space 1377

/* Persistent per-row bank choices in the unused tail of the fixed 51-byte
 * row-selector region. The audio workspace starts separately at 0xD9F. */
.section .rowtypes,"aw",@nobits
.global stock_row_types
.type stock_row_types,@object
.size stock_row_types,32
stock_row_types:
.space 32
