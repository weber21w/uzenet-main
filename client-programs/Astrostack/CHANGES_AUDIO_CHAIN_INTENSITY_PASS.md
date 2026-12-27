# Astrostack audio chain intensity pass

This pass keeps the standard Uzebox MIDI music path and the existing one-frame
SFX arbiter, but makes score/chain audio scale with combo size.

## Changes

- Changed `AS_SfxChain()` to accept the current chain count.
- First clears now use a softer "score" profile instead of the full chain cue:
  - lower priority than true chains
  - lower volume
  - shorter music duck
  - shorter FX busy guard
- Chain count 2+ now uses the existing chain profile.
- Chain count 4+ now escalates to a big-chain profile:
  - full volume
  - longer music duck
  - longer FX busy guard
  - longer chain cooldown
- Added dedicated constants for the score and big-chain profiles:
  - `AS_SFX_PRIO_SCORE`
  - `AS_SFX_VOL_SCORE`
  - `AS_SFX_VOL_CHAIN_BIG`
  - `AS_COOLDOWN_CHAIN_BIG`
  - `AS_FX_BUSY_SCORE`
  - `AS_FX_BUSY_CHAIN_BIG`
  - `AS_DUCK_SCORE`
  - `AS_DUCK_CHAIN_BIG`
- Updated scoring logic to call `AS_SfxChain(p[i].chain)` after incrementing the chain count.

## Why

Before this pass, a routine first clear and a large combo sounded essentially the
same.  That made the audio less informative during busy versus rounds.  The new
routing gives small clears a lighter confirmation sound while letting larger
chains cut through the music and control chatter.

## Verification

Host-side syntax checks passed for:

- audio disabled / netplay disabled
- audio enabled / netplay disabled
- audio disabled / netplay enabled
- audio enabled / netplay enabled

A real AVR/Uzebox build was not run in this environment because the AVR toolchain
is not installed here.
