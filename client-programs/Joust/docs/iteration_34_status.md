# Iteration 34 status

Focus: first AVR-facing Uzebox module layout.

## Added

- `joust_main.c` at the project root as the future Uzebox entry point.
- `joust_video_mode3like.c/.h` at the project root.
- `default/Makefile` with only the Makefile under `default/`, compiling source files from the project root, `src/`, and `uzebox/`.
- Desktop `make uzebox-port-check` target.

## Mode-3-like video scaffold

`JoustVideoMode3Like_BuildFrame()` now consumes the existing `JoustUzeboxFrame` backend output and prepares:

- linear 20x24 tile VRAM
- 8x8 sprite cell list
- sprite/overflow/source-view stats

The actual AVR renderer is still a weak hook:

```c
void JoustVideoMode3Like_PlatformPresent(
	const u8 *tile_vram,
	const JoustUzeboxSprite *sprites,
	u8 sprite_count,
	const JoustVideoMode3LikeStats *stats);
```

A later custom video mode can override that hook and copy the frame into its scanline/object data.

## Verified

Desktop build/test/export/preview still passes, and `make uzebox-port-check` builds/runs the Uzebox-facing entry/video module as a desktop stub.

The `default/Makefile` was dry-run checked. A real AVR build still needs the actual Uzebox kernel/video-mode files and controller/audio hooks.
