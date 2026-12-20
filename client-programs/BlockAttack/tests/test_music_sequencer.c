#include <assert.h>
#include <string.h>
#include "ba_sound.h"
#include "ba_video.h"

static void reset_note_log(void)
{
    stub_sound_note_count = 0u;
    memset(stub_sound_note_channel_count, 0, sizeof(stub_sound_note_channel_count));
    memset(stub_sound_last_note, 0, sizeof(stub_sound_last_note));
    memset(stub_sound_last_note_patch, 0, sizeof(stub_sound_last_note_patch));
    memset(stub_sound_last_note_volume, 0, sizeof(stub_sound_last_note_volume));
}

int main(void)
{
    BA_Versus vs;
    unsigned before;
    unsigned i;
    memset(&vs, 0, sizeof(vs));
    BA_SoundInit();

    reset_note_log();
    BA_SoundSetMusicTheme(0u);
    BA_SoundResetMatch();
    BA_SoundProcessFrame(&vs, BA_START_OVERLAY_NONE, 0u, 1u);
    assert(stub_sound_note_channel_count[0] == 1u);
    assert(stub_sound_note_channel_count[1] == 1u);
    assert(stub_sound_last_note[0] == 60u);
    assert(stub_sound_last_note[1] == 36u);

    before = stub_sound_note_count;
    for (i = 0u; i < 7u; i++)
        BA_SoundProcessFrame(&vs, BA_START_OVERLAY_NONE, 0u, 1u);
    assert(stub_sound_note_count == before);
    BA_SoundProcessFrame(&vs, BA_START_OVERLAY_NONE, 0u, 1u);
    assert(stub_sound_note_count == before + 1u); /* next lead step */
    assert(stub_sound_last_note[0] == 63u);

    before = stub_sound_note_count;
    BA_SoundProcessFrame(&vs, BA_START_OVERLAY_NONE, 1u, 1u);
    assert(stub_sound_note_count == before + 2u); /* silence lead + bass */
    before = stub_sound_note_count;
    BA_SoundProcessFrame(&vs, BA_START_OVERLAY_NONE, 1u, 1u);
    assert(stub_sound_note_count == before);      /* pause does not retrigger */
    BA_SoundProcessFrame(&vs, BA_START_OVERLAY_NONE, 0u, 1u);
    assert(stub_sound_note_count > before);       /* resume immediately */

    reset_note_log();
    BA_SoundSetMusicTheme(3u);
    BA_SoundResetMatch();
    BA_SoundProcessFrame(&vs, BA_START_OVERLAY_NONE, 0u, 1u);
    assert(stub_sound_last_note[0] == 63u);        /* +3 semitone theme */

    before = stub_sound_note_count;
    vs.finished = 1u;
    BA_SoundProcessFrame(&vs, BA_START_OVERLAY_NONE, 0u, 1u);
    assert(stub_sound_note_count == before + 2u); /* music channels silenced */
    return 0;
}
