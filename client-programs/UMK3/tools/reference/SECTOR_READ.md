# Sector-limited loading with Petit FAT

`source_disk_read.sector_read` generates a local `pf_read_sector` entry from
the SDK's original `pf_read` body. Its only control-flow change is replacing
the outer repeat with a single iteration. The original general `pf_read`
remains in the generated source for other callers; unused code is removed
by the linker.

The game already limits each request to
`min(bytes_left,512-(file_pointer&511))`. It checks both the return code and
the returned byte count before copying to SPI RAM. File-size clipping,
zero-length reads, file flags, cluster lookup, partial-sector reads, aborts,
and FAT traversal code are retained. The fixed single-UZE filename and
fragmented FAT12/16/32 support are preserved. No SDK file is modified.

Portable host tests execute the original and generated C functions at every
sector offset, representative cluster sizes1/2/8/128, request and EOF edges,
and injected disk/cluster errors. They compare returned values, all changed
file fields, traversal/read traces, buffer bytes and surrounding canaries.
Disabled/closed states and forwarding reads are also compared. The original
function is the portable C baseline; no optimized assembly is introduced.

The loader-only trial saves80 linked flash bytes at unchanged static SRAM.
Combining it with the separately required native ordinary-dispatch correction
uses more code overall; the current prototype is still oversized. Real-ROM
loading checks measure cold/warm behavior, compare the full resident graphics
bank after both loads, and require an active stack probe. The loading path
still uses the existing raster-safe128-byte SPI writes and SD bus guard.

```sh
UMK3_DISK_SANITIZE=1 python3 -m unittest discover -s tools -p test_sector_read.py -v
```
