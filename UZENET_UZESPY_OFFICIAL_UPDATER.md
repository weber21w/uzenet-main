# UzeSpy official ROM updater

The Official ROM Catalog is the sole source of release identity and update data.
UzeSpy accesses it through Room tunnel 5 (`TUNNEL_UPDATER`). Under Provisioning
V2, UNTool has already created the saved mutual-TLS passthrough connection, so
UzeSpy does not contain a hostname, device code, TLS setup, `CIPSTART`, or
`+IPD` parser.

## Compact client commands

All multibyte integers are little-endian.

- Check one ROM: `[0x01][room_id:8][local_build:u32]`
- List official ROMs: `[0x02]`
- Download one ROM: `[0x03][room_id:8][build:u32]`

The compact list/get commands return `E`/`L` and `S`/`D`/`Z` messages. Normal
ROMs transfer as the deterministic 61,952-byte padded UZE. If the UZE header
declares a dependency, the transfer is the complete file: 61,952 bytes plus the
32-bit dependency length. `D` chunks contain a contiguous 32-bit offset and at
most 64 bytes. `Z` contains a 32-bit final size and CRC32. Clients require
contiguous offsets and verify both before commit.

This is required for self-contained `UN_TOOL.UZE`, whose fixed 4 MiB firmware
slot occupies part of the active 4,256,768-byte image. Internal update storage
brings the complete fixed-size file to 8,514,048 bytes. For a same-sized installed target,
the updater must overwrite the existing allocation in place rather than unlink
and recreate the file; that preserves the FAT cluster chain and avoids
fragmentation. A journal/recovery-ROM path remains responsible for interrupted
updates.

## Bootstrap

UzeSpy starts UART at 9600, sends raw `0x37`, expects `0x38`, then sends the
normal ROM identity over the saved TLS stream. If unavailable it should hand off
to UNTool. A live baud increase uses guarded `+++`, `UART_CUR`, and
`AT+CIPSEND` to return to the same passthrough socket. Firmware-owned
`CIPRECONNINTV` owns reconnect.

Production updater pacing remains 10 ms per 64-byte ROM chunk; the existing
message-preserving sidecar queue limits still apply.
