Portable UART-fix evidence copied on 2026-11-01.

The five evidence files match the emulator documentation/uart-txc-handoff/
copy. They preserve the local CUzeBoxEX UART patch when only this UNOS game
directory is transferred. The emulator itself is a separate project, not the
included UNOS AVR kernel.

manifest.json paths refer to the emulator source root, not this game directory.
The Windows executable, full logs, snapshots and benchmark scripts are not
included here. Read ../../DEVELOPMENT_HANDOFF.txt for context, current source
locations, validation limits, Linux setup and publication status.

The active Windows emulator source already includes the patch. Review it
before applying to another checkout and do not apply it twice. The patch is
relative to our local pre-fix source, not guaranteed to fit future upstream.
