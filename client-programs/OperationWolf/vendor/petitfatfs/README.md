Petit FatFs R0.03a (2019 ChaN), copied from the surrounding Uzebox SDK.
The source notices and license are retained in pff.c and pff.h.

This snapshot includes the SDK's pf_open_root_sfn helper. Operation Wolf opens
the exact padded FAT name "OPWOLF  UZE" in the root, allowing the linker to
discard the generic pathname parser. FAT16/FAT32 directory and cluster handling
remain shared with pf_open. SD I/O stays in the SDK's diskio.c, with the project's
stale-SPIF handoff fix applied by tools/build.py. No storage work is added to
combat or scanout.
