# EX compile guard fix

- Guarded the MIDI-only `TriggerCommon(Track *)` declaration with `ASTROSTACK_ENABLE_AUDIO`.
  The EX build uses `MUSIC_ENGINE=STREAM` and intentionally has no kernel `Track` type.
- Removed the unused local `pawn` variable from `AISimulateMove()`.
- Removed four dead static helpers that were already unused and only generated warnings:
  `SetSprite()`, the disabled legacy `Intro()`, `DrawDec2()`, and `DrawNetDiagLine()`.
- Extended `validate_dual_audio.py` so the MIDI `Track` declaration cannot leak back into EX builds.

This pass addresses the reported hard compile error before the EX link stage.
