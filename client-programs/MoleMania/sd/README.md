# SD files

The normal SPI graphics build needs an SD card and 128 KiB SPI RAM.
Copy `default/MOLEMANI.UZE` to the SD root with that exact filename.
The game reads its bundled `MOLE.DAT` asset pack directly; alternatively copy
`default/spi/MOLE.DAT` to the root. Use a FAT card supported by Uzebox Petit FAT.
The file can be fragmented because graphics use ordinary FAT file reads.

Music and sound effects remain in AVR flash in the current build.
`MOLEMUSC.DAT` in this folder is an older experimental music image and is
not required by either the current SPI build or the Pass 20 flash build.
