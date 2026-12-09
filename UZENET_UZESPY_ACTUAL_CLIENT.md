# Actual UzeSpy client integration

The software simulator under `uzenet-sim/` exercises the live Identity, Room,
ROM-updater and Radio daemons. The separately maintained AVR UzeSpy source must
follow the same compact tunnel-5 contract when updated.

## Runtime network contract

Under Provisioning V2 the ESP starts in the already-authenticated saved mutual-TLS
passthrough connection. UzeSpy therefore:

1. starts the AVR UART at the UNTool-owned persistent 9600 baud;
2. sends raw `0x37` and requires raw `0x38`;
3. sends its normal certificate-only Room identity directly on that stream;
4. may use guarded `+++`, `UART_CUR=115200`, then `AT+CIPSEND` to return to the
   same passthrough connection;
5. never writes `UART_DEF`, opens `CIPSTART`, parses `+IPD`, or stores a UzeNet
   hostname/device credential.

## Official-ROM transfer contract

Tunnel 5 uses 32-bit file sizes and 32-bit chunk offsets. Normal UZEs transfer as
61,952-byte deterministic padded files. Dependency-bearing UZEs transfer their
full exact size (`61,952 + dependencyLen`). This includes the fixed-size
8,514,048-byte `UN_TOOL.UZE`, whose declared tail includes internal update storage.

When an installed file already has exactly the incoming size, the normal commit
path must overwrite its existing sectors in place and preserve its FAT cluster
chain. In particular, UNTool must not be unlinked and recreated during routine
updates; its 4 MiB firmware reserve exists specifically so future approved ESP-AT
images can grow without changing the allocation.

## Interrupted-update recovery

The older 61,952-byte `UZRECOVR.UZE` copy is sufficient as an offline shadow only
for ordinary padded ROMs; it cannot contain a multi-megabyte dependency-bearing
image. Large same-sized targets therefore use the updater journal/recovery-ROM
path: the journal records target/build/size/CRC/progress, the target allocation is
kept intact, and a recovery boot can resume or re-download the official image.
A second 4.25 MiB shadow copy is deliberately not required merely to update
UNTool.

The current server and simulator enforce these V2 transfer and in-place-update
semantics. Apply the corresponding storage changes to the separately maintained
AVR UzeSpy source before treating large dependency-bearing updates as hardware
validated.
