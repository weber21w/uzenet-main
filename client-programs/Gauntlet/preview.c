#include "monsters.h"
#include "link.h"
#include "preview.h"
#include "characters.h"
#if GAUNTLET_LOCAL_PREVIEW
_Static_assert(sizeof(HeroPreview)==5,"Assembly preview layout");
u16 preview_pad,preview_confirm;
#if GAUNTLET_C_REFERENCE
#include "preview.inc"
#endif
#endif
