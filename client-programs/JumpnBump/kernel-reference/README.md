# Retained kernel references

Build 60 removes 306 unused, unchanged upstream files from the game's private
`kernel/` directory (3,549,353 source bytes). This includes other video modes,
stock mixers, GUI, keyboard and unused filesystem implementations.

`unused-upstream.tar.gz` preserves those exact files. `PRUNED.json` records
their original hashes, the verified archive hash, the retained files, and the
native/C-reference dependency scans used to select them. `UPSTREAM_MANIFEST.json`
in the active kernel remains the original 316-file provenance record.
No files were removed from `C:/uzebox-master/kernel`.

The remaining `kernel/uzeboxCore.c` is the scalar/configuration reference;
production does not compile it. All kernel execution comes from assembly.
The hand-maintained `kernel/startup.s`, `io_table.inc` and `uart_tx.s` are included
from `assembly/support.s` at their original link positions. Keeping them there
preserves the existing object/SRAM ordering and original import replay.

The private kernel now supports this game's Mode-18 profile. Historical video
modes require an external complete kernel and explicit C configuration; the
Makefile diagnoses that choice before trying to include missing video modes.
The archive can also be inspected/extracted separately without putting unused
sources back into the production tree. Include this archive and PRUNED.json
when distributing a complete copy of these retained references.

Checks: `tools/check_private_kernel.py` verifies every archived file, all
original shared-kernel hashes and current private build dependencies.
`tools/prune_private_kernel.py` rescans the native and C-reference dependency
closures; after pruning it reports zero further unused files. It refuses to
archive a modified or unrecognized source and never overwrites an archive.
