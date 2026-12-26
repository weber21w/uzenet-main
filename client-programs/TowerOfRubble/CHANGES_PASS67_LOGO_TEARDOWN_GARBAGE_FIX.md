# Pass 67: D3th logo teardown garbage fix

The EX intro no longer clears RAM tiles 0..19 immediately after the D3thAdd3r logo rectangle is removed from VRAM.

On hardware, the Mode 3 renderer can briefly see stale RAM-tile references after the foreground code changes the VRAM rectangle. Clearing the logo pixel slots one frame later caused a short burst of garbage tiles where the logo had been drawn. The teardown now:

1. replaces the logo rectangle with a ROM blank tile,
2. waits several frames, and
3. leaves the old logo pixel data alone until normal title setup later reuses `ram_tiles[]`.

This keeps the visible rectangle blank instead of showing corrupted logo leftovers during the transition to the title screen. No persistent SRAM is added.
