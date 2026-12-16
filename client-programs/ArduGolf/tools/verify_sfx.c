#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define PROGMEM
#define PC_ENV_SPEED 0
#define PC_NOISE_PARAMS 1
#define PC_WAVE 2
#define PC_NOTE_UP 3
#define PC_NOTE_DOWN 4
#define PC_NOTE_CUT 5
#define PC_NOTE_HOLD 6
#define PC_ENV_VOL 7
#define PC_PITCH 8
#define PATCH_END 0xff

typedef struct PatchStruct
{
    unsigned char type;
    const char *pcmData;
    const char *cmdStream;
    unsigned int loopStart;
    unsigned int loopEnd;
} Patch;

#include "../data/ArduGolfSounds.inc"

typedef struct
{
    const char *name;
    const char *stream;
    size_t bytes;
    unsigned char type;
} sfx_desc;

static const sfx_desc effects[AG_PATCH_COUNT] =
{
    { "shot body",     ag_patch_shot_body,     sizeof(ag_patch_shot_body),     0 },
    { "shot click",    ag_patch_shot_click,    sizeof(ag_patch_shot_click),    1 },
    { "impact",        ag_patch_impact,        sizeof(ag_patch_impact),        1 },
    { "out of bounds", ag_patch_out_of_bounds, sizeof(ag_patch_out_of_bounds), 0 },
    { "hole",          ag_patch_hole,          sizeof(ag_patch_hole),          0 },
};

static void fail(const char *name, const char *message)
{
    fprintf(stderr, "SFX verification failed for %s: %s\n", name, message);
    exit(EXIT_FAILURE);
}

int main(void)
{
    size_t total_bytes = 0;

    for(unsigned int i = 0; i < AG_PATCH_COUNT; ++i)
    {
        const sfx_desc *desc = &effects[i];
        const unsigned char *p = (const unsigned char *)desc->stream;
        size_t pos = 0;
        unsigned int duration = 0;
        bool terminated = false;

        if(ag_sound_patches[i].cmdStream != desc->stream)
            fail(desc->name, "patch table points at the wrong stream");
        if(ag_sound_patches[i].type != desc->type)
            fail(desc->name, "patch table has the wrong channel type");
        if(ag_sound_patches[i].pcmData != NULL)
            fail(desc->name, "unexpected PCM data pointer");

        while(pos < desc->bytes)
        {
            unsigned int delta;
            unsigned int command;

            if(pos + 2u > desc->bytes)
                fail(desc->name, "truncated command header");

            delta = p[pos++];
            command = p[pos++];
            duration += delta;

            if(command == PATCH_END)
            {
                if(delta != 0u)
                    fail(desc->name, "PATCH_END must have zero delta");
                if(pos != desc->bytes)
                    fail(desc->name, "bytes follow PATCH_END");
                terminated = true;
                break;
            }

            if(command > PC_PITCH)
                fail(desc->name, "uses a command disabled by the Makefile");
            if(pos >= desc->bytes)
                fail(desc->name, "missing command parameter");
            ++pos;
        }

        if(!terminated)
            fail(desc->name, "missing PATCH_END");
        if(duration == 0u)
            fail(desc->name, "zero-duration effect");

        printf("PASS %-13s type=%u bytes=%zu duration=%u VSyncs\n",
            desc->name, desc->type, desc->bytes, duration);
        total_bytes += desc->bytes;
    }

    printf("PASS %u patches, %zu command bytes\n", AG_PATCH_COUNT, total_bytes);
    return EXIT_SUCCESS;
}
