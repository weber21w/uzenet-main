/* Keep custom mixer selection in source, avoiding shell-dependent quoting. */
#if CUSTOM_SOUND_MIXER
#define CUSTOM_MIXER_FILE "mixer.s"
#endif
#include <uzeboxSoundEngineCore.s>
