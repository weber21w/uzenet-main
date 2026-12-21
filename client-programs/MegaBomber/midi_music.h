#ifndef MEGABOMBER_MIDI_MUSIC_H
#define MEGABOMBER_MIDI_MUSIC_H
/* The same theme flag survives child-ROM handoffs in both audio editions. */
#define MB_MIDI_THEME_EXTREME 0x04U
void MbMidiSelectMatch(void);
u8 MbMidiCacheMask(void);
void MbMidiRestoreTheme(u8 flags);
void MbMidiStartBattle(void);
void MbMidiEnterCritical(void);
#endif
