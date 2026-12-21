// Offline DSP-write trace hook; SNES_SPC already provides this extension point.
void megabomber_dsp_write(int clock, int reg, int value);
#define SPC_DSP_WRITE_HOOK megabomber_dsp_write
