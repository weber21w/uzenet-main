# Pass 217 - stock-tail staged mixer

Pass216 reached the SPI-RAM probe but hardware sync was badly displaced while staged audio was still disabled. The loader was therefore exercising only the mixer silent path.

Pass217 makes that silent path enter the exact `soundMixerVsyncControl.s` sync tail at cycle 59, matching the known-good mixer internally rather than only matching its 135-cycle total. The HSync dispatcher preserves the stock r16/r17/r18/ZL ABI. The running staged decoder also now saves/restores ZL and is rebalanced to the same 135-cycle HSync total.

After preload and the first prepared frame, gameplay remains silent for 60 fields before `M18StageAudioStart()`. This separates conventional-raster/mixer stability from the transition to scanline ADPCM decode.
