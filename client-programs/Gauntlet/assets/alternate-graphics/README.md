# Alternate hero visual experiment

`source.png` is the user's supplied, unmodified sprite sheet. `atlas.json`
records its grid. The body banks begin at cells 396, 433, 470 and 507 for
warrior, valkyrie, wizard and elf. Cells are 16 by 16, with 18-pixel pitch,
starting at (3,5). Magenta is transparent; black remains opaque.

Run `python tools/preview_alternate_heroes.py` from the game directory to
capture the original and alternate bodies through the actual AVR compositor.
It reuses `default/cuzebox.exe`, copies only the cartridge and symbols into
disposable folders, and injects artwork/palette data while emulation is paused.
It does not alter the distributed cartridge or runtime code. Output is in
`build/alternate-heroes/`, including `comparison.png` and per-character captures.

The trial replaces the same two 3,072-byte hero frame banks and existing
palette buffers. Palette fitting reserves exact background colors and the
existing pinned floor/marker/projectile entries, then allocates hero colors
in frequency order. Overflow colors use the nearest available nontransparent
entry. Existing projectiles and special enemies are remapped to the new pool;
their original source artwork is retained. The third body pose is provisionally
assigned to the game's attack pose. UI portraits are unchanged.

Level-one actual-emulator captures pass for all four heroes. The elf retains
all seven DAC colors; warrior retains seven of eight, wizard seven of eight,
and valkyrie six of eight. The 1,616 room/ordered-hero-pair palette audit keeps
all background colors exact. Of those combinations, 466 also preserve every
hero color. Single-hero exact counts across the 101 captured rooms are 55 for
warrior, 32 for valkyrie, 55 for wizard and 70 for elf. The audit includes the
extra captured room; it does not expand required gameplay coverage.

This is a visual prototype, not the finished graphics build option. A
cartridge implementation still needs expanded hero remapping metadata and
loader integration, including level transitions, pause reloads and co-op.
The existing compositor and frame storage fit the art, but additional opaque
pixels can cost composition cycles. No full-frame timing claim is made.
No alternate build has been published.
