# Iteration 47 status

Adds a compact VRAM update command list for the 160x192 Mode-3-like renderer.

## Added

- `JoustVideoMode3LikeVramUpdateCommand` with `{ tile_index, tile_id }`.
- One command per dirty background tile.
- First frame emits all 480 tile updates.
- Unchanged frames emit zero tile updates.
- Manual dirty marks append deduplicated update commands.
- `JoustVideoMode3Like_RebuildVramUpdateCommands()` can regenerate the command list from the dirty flags.
- `JoustVideoMode3Like_ApplyVramUpdateCommands()` applies commands to an external tile VRAM buffer.
- Stats now expose update command count and overflow count.

## Purpose

The future Uzebox renderer should not need to scan all 20x24 background tiles every frame. It can apply this compact command list before sprite rendering:

```c
const JoustVideoMode3LikeVramUpdateCommand *cmds = JoustVideoMode3Like_GetVramUpdateCommands();
u16 count = JoustVideoMode3Like_GetVramUpdateCount();
```

Each command updates exactly one background tile index in the linear 20x24 tile VRAM.

## Verified

- Desktop gameplay tests.
- Asset export.
- Preview export.
- Mode-3-like desktop port check.
- Normal desktop demo.
- AVR default dry-run.
- Optional Mode 24 RLE desktop and AVR dry-runs still build.
