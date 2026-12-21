/*
 * Mode 14 test harness sound-core wrapper.
 *
 * The graphics test requires the normal VSYNC audio/sync path.  Include the
 * kernel definitions first, then force SOUND_MIXER after all default/video-mode
 * definitions have been seen before pulling in uzeboxSoundEngineCore.s.
 * This guarantees soundMixerVsync.s is selected and therefore emits mix_buf,
 * mix_pos and mix_bank, regardless of any defaults in the surrounding tree.
 */
#include <avr/io.h>
#include <defines.h>

#undef SOUND_MIXER
#define SOUND_MIXER MIXER_TYPE_VSYNC

#include <uzeboxSoundEngineCore.s>
