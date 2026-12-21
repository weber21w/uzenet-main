/* SRAM-free source pitch for the two pause voices. */
#ifndef MB_MIDI_PAUSE_PITCH_H
#define MB_MIDI_PAUSE_PITCH_H
#include "midi_bell_pitch.h"
#define MB_PAUSE_FX 10
#ifndef __ASSEMBLER__
_Static_assert(offsetof(struct TrackStruct,fxPatchNo)==MB_PAUSE_FX,"pause FX offset");
void MidiPauseTick(struct TrackStruct *base);
#endif
#endif
