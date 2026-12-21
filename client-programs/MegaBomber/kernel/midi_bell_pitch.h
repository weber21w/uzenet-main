/* Shared ABI for the SRAM-free, stage-local bell pitch curves. */
#ifndef MB_MIDI_BELL_PITCH_H
#define MB_MIDI_BELL_PITCH_H
#define MB_BELL_TRACK_SIZE 16
#define MB_BELL_NOTE_VOL 5
#define MB_BELL_PLAYING 8
#define MB_BELL_PROGRAM 9
#define MB_BELL_AGE 13
#ifndef __ASSEMBLER__
#include <stddef.h>
_Static_assert(sizeof(struct TrackStruct)==MB_BELL_TRACK_SIZE,"bell track stride");
_Static_assert(offsetof(struct TrackStruct,noteVol)==MB_BELL_NOTE_VOL,"bell volume offset");
_Static_assert(offsetof(struct TrackStruct,patchPlaying)==MB_BELL_PLAYING,"bell playing offset");
_Static_assert(offsetof(struct TrackStruct,patchNo)==MB_BELL_PROGRAM,"bell program offset");
_Static_assert(offsetof(struct TrackStruct,patchPlayingTime)==MB_BELL_AGE,"bell age offset");
_Static_assert(offsetof(struct TrackStruct,priority)==0,"bell priority offset");
void MidiBellTick(void);
#endif
#endif
