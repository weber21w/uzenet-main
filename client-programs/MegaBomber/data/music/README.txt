MegaBomber source music

These FLAC files are the canonical, lossless soundtrack masters. Keep them in
this directory under stable role-based names. The EX build converts them to
unsigned 8-bit mono 15,180 Hz PCM internally, trims the runtime clips, and then
encodes 2-bit ADPCM for the direct scanline mixer; generated raw files are not
stored here.  Long music is divided into independently encoded scanline segments
that chain without a decoded PCM frame buffer.

Runtime names:
  title.flac           dedicated one-shot title music
  prebattle.flac       retained previous title/setup source (not routed by ADPCM4)
  ready.flac           pre-match cue
  battle0.flac         Bombing Melee
  battle0-critical.flac  Bombing Melee (Critical)
  battle1.flac         Extreme Chaos
  battle1-critical.flac  Extreme Chaos (Critical)
  draw.flac            Bad Luck / draw cue
  trophy.flac          trophy cue
  winner.flac          match-winner loop derived from supplied 10b The Winner!.mp3
  pause.flac           pause loop

Retained source-library cues not yet routed by the current runtime:
  getready.flac        Get Ready!
  blownup.flac         Blown Up!

source_manifest.json records provenance, audio metadata, and hashes. The legacy
FLAC contents were not transcoded or modified when moved and renamed. winner.flac
is the pass295 exception: it keeps the two strong pre-fade passes of the supplied
10b The Winner!.mp3 and uses a 100 ms cyclic crossfade to make a 21.55 s loop.
