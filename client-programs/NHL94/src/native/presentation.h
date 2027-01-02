#pragma once
#define NHL_FEATURE_ICON_PASS 1
#define NHL_FEATURE_SHOOTOUT 2
#define NHL_FEATURE_PLAYOFF 4
#define NHL_FEATURE_CUP 8
#define NHL_FEATURE_INTERMISSION 16
/* The legacy atlas-byte slots are unused by the native pose renderer.
 * Reuse them for live presentation without enlarging the 120-byte packet.
 * Pause settings retain their existing overrides in these slots. */
#define VIEW_FLAGS 14
#define VIEW_WHISTLE 18
#define VIEW_GROUND_Y 22
#define VIEW_PUCK_HEIGHT 26
#define VIEW_FACE_HOME 30
#define VIEW_FACE_AWAY 34
#define VIEW_FACE_REF 38
#define VIEW_FACE_FLIPS 42
#define VIEW_ICON_SEAT 46
#define VIEW_ICON_BA 50
#define VIEW_ICON_YX 54
#define VIEW_SFX 58 /* Bits 0..3: SFX cue, bits 4..5: PP side (1=H,2=V), bit 6: organ. */
#define VIEW_SFX_PP_HOME 16
#define VIEW_SFX_PP_AWAY 32
#define VIEW_SFX_ORGAN 64
#define VIEW_PENALTY_BASE 26 /* Stoppage-only union: 3 records at 26+12*n, stride4. */
#define VIEW_PENALTIES 16
#define VIEW_PENALTY_COUNT_SHIFT 5
#define VIEW_PENALTY_MORE 128
/* Non-penalty union flags in VIEW_FLAGS (valid only when !(VIEW_FLAGS & VIEW_PENALTIES)). */
#define VIEW_STOP_DETAIL 32 /* Goal/injury detail in snapshot[26,30,34,38] during stoppage. */
#define VIEW_LINE_CHANGE 64 /* Live on-ice line-change box in snapshot[30,34,38,42]. */
#define VIEW_STOPPED 1
#define VIEW_FACEOFF 2
#define VIEW_AIRBORNE 4
#define VIEW_ICON_PASS 8
