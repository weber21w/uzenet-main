# Astrostack audio patch routing pass

Focus: make the previous audio-priority layer use the Astrostack-specific effect
patches instead of routing several unrelated gameplay cues through the same
legacy patch IDs.

## Changes

- Re-routed one-shot gameplay SFX onto the custom patch range already present in
  `data/patches.inc`:
  - `AS_SFX_MOVE` / `AS_SFX_MENU` -> patch 32
  - `AS_SFX_ROTATE` / `AS_SFX_CHAIN` -> patch 33
  - `AS_SFX_SELECT` / `AS_SFX_READY` / `AS_SFX_COUNTDOWN` / `AS_SFX_GO` -> patch 34
  - `AS_SFX_LOCK` / `AS_SFX_DROP` -> patch 35
  - `AS_SFX_LOSS` -> patch 36
  - `AS_SFX_BOMB` -> patch 37
  - `AS_SFX_REJECT` remains on the legacy noise patch 1
- Added comments documenting why patches 32-37 are used for Astrostack-specific
  event cues.
- Added a distinct `AS_SfxRotate()` helper so rotations no longer share the same
  helper/cooldown as horizontal movement.
- Added independent rotation cooldown state:
  - `g_as_sfx_cd_rotate`
  - `AS_COOLDOWN_ROTATE`
- Adjusted low-level movement/menu volumes down slightly so frequent UI and
  movement cues should sit below chain, bomb, GO, and loss cues.
- Updated rotation handling in `STATE_MOVING` to call `AS_SfxRotate()` instead of
  `AS_SfxMove()`.

## Why this pass matters

The previous pass added priority arbitration, but multiple events still shared
patch IDs:

- move and loss both used patch 0
- reject and bomb both used patch 1
- drop and countdown both used patch 34
- GO and lock both used patch 35

That made the priority system cleaner internally, but still left the audible
result too ambiguous. This pass separates the audible event classes so the player
can distinguish frequent movement, rotations, locks/drops, chains, bombs, and
losses more reliably.

## Verification

Host-side syntax checks passed with these configurations:

- audio disabled, netplay disabled
- audio enabled, netplay disabled
- audio disabled, netplay enabled
- audio enabled, netplay enabled

A real AVR/Uzebox build was not run in this environment because the AVR toolchain
is not installed here.
