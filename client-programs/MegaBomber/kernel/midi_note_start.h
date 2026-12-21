/* Compact track/mixer ABI used by the stack-free native note starter. */
#ifndef MB_MIDI_NOTE_START_H
#define MB_MIDI_NOTE_START_H
#include <stddef.h>
_Static_assert(CHANNELS==5 && sizeof(struct TrackStruct)==16,"native note track layout");
_Static_assert(sizeof(struct PatchStruct)==4,"native note patch layout");
_Static_assert(sizeof(struct MixerChannelStruct)==6,"native note mixer stride");
#define MB_NOTE_FIELD(field,offset) _Static_assert(offsetof(struct TrackStruct,field)==offset,"native note " #field)
MB_NOTE_FIELD(priority,0); MB_NOTE_FIELD(note,1); MB_NOTE_FIELD(tremoloLevel,3);
MB_NOTE_FIELD(noteVol,5); MB_NOTE_FIELD(envelopeVol,6); MB_NOTE_FIELD(envelopeStep,7);
MB_NOTE_FIELD(patchPlaying,8); MB_NOTE_FIELD(patchNo,9); MB_NOTE_FIELD(patchNextDeltaTime,11);
MB_NOTE_FIELD(patchCurrDeltaTime,12); MB_NOTE_FIELD(patchPlayingTime,13);
MB_NOTE_FIELD(patchCommandStreamPos,14);
#undef MB_NOTE_FIELD
#endif
