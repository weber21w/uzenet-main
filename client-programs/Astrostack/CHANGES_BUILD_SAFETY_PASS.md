# Build Safety Pass

- Added `tools/validate_audio_patches.py` and integrated it into `make validate`.
- The validator checks:
  - balanced patch-table braces,
  - contiguous `patch00` through `patch46` command streams,
  - matching and ordered `PatchStruct` entries,
  - `AS_SFX_FIRST` / `AS_SFX_LAST` consistency,
  - type-2 channel-5 routing for all custom SFX,
  - absence of incompatible `PC_WAVE` commands in channel-5 streams,
  - `PC_NOTE_CUT` occurring before `PATCH_END`.
- Added a `preflight` target that reports missing AVR tools, kernel source, or
  `packrom` before compilation begins.
- Fixed the `.uze` target dependency: it now depends on the generated `.hex`
  rather than only the `.elf`. This removes a parallel-build race under
  `make -j` where `packrom` could execute before `avr-objcopy` produced the HEX.
- Removed the leading `-` from the `packrom` command. Packaging failures are no
  longer silently ignored; `make` only succeeds when the `.uze` is produced.
