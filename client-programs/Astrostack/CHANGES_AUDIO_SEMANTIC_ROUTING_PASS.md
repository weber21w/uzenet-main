# Astrostack audio semantic-routing pass

This pass keeps the standard Uzebox MIDI engine path intact and makes the SFX
routing/tuning more semantically explicit.

## Changes

- Re-routed rotation feedback away from the chain/scoring patch.
  - `AS_SFX_ROTATE` now uses patch `32`, the same light control-feedback patch
    family as move/menu sounds.
  - Scoring and chain cues remain on patch `33`.
- Added an explicit `AS_SFX_SCORE` constant for first clears.
  - `AS_SfxChain(chain)` now selects `AS_SFX_SCORE` for chain `1` and
    `AS_SFX_CHAIN` for chain `2+`.
  - This keeps the previous intensity logic but makes future score-vs-chain
    routing easier to tune without touching gameplay logic.
- Added separate select/confirm tuning constants:
  - `AS_SFX_VOL_SELECT`
  - `AS_FX_BUSY_SELECT`
- Added separate countdown tuning constants:
  - `AS_SFX_VOL_COUNTDOWN`
  - `AS_FX_BUSY_COUNTDOWN`
- `AS_SfxSelect()` no longer borrows ready/countdown volume and busy timing.
- `AS_SfxCountdown()` no longer borrows ready/select volume and busy timing.
- Converted the header-level `db()` helper to `static inline void db(void)`.
  - This avoids a duplicate-symbol trap if another C file includes
    `AstroPile.h` in a future mixer or helper-module build.

## Rationale

The previous patch-routing pass gave rotation its own helper and cooldown, but
rotation still used the same patch ID as scoring/chain events. That made ordinary
control feedback too similar to real score feedback. This pass keeps small,
frequent control cues together and reserves the score/chain patch family for
actual board events.

## Verification

Host-side syntax checks passed for:

- audio disabled / netplay disabled
- audio enabled / netplay disabled
- audio disabled / netplay enabled
- audio enabled / netplay enabled

A real AVR/Uzebox build was not run in this environment because the AVR toolchain
is not installed here.
