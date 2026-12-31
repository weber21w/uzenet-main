#pragma once
#define NHL_FEATURE_ICON_PASS 1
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
#define VIEW_PENALTY_BASE 26 /* Stoppage-only union: 3 records at 26+12*n, stride4. */
#define VIEW_PENALTIES 16
#define VIEW_PENALTY_COUNT_SHIFT 5
#define VIEW_PENALTY_MORE 128
#define VIEW_STOPPED 1
#define VIEW_FACEOFF 2
#define VIEW_AIRBORNE 4
#define VIEW_ICON_PASS 8
