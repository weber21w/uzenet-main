Astro Stack EX requires the kernel custom-mixer support present in this defines.h.

Replace kernel/defines.h in the Uzebox tree with this version (or merge the
MIXER_TYPE_CUSTOM / overrideable AUDIO_OUT_*_CYCLES changes) before building.
No uzeboxCore.c custom flag is required: MIXER_TYPE_CUSTOM defaults NO_CHANNELS=1
and does not enter the VSYNC mix_buf initialization path.
