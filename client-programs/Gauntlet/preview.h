#pragma once
#include <stdint.h>
/* Display state only: never serialized, hashed, or copied into the world. */
#ifndef GAUNTLET_LOCAL_PREVIEW
#define GAUNTLET_LOCAL_PREVIEW (!GAUNTLET_TAS_COMPAT)
#endif
#if GAUNTLET_LOCAL_PREVIEW && GAUNTLET_TAS_COMPAT
#error Local preview is disabled in TAS builds
#endif
typedef struct {uint16_t x,y;uint8_t pose;} HeroPreview;
#if GAUNTLET_LOCAL_PREVIEW
extern uint16_t preview_pad,preview_confirm;
void PreviewLocal(HeroPreview *view);
#endif
