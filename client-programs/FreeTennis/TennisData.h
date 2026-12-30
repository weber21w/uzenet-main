#pragma once
#include "TennisTypes.h"

/* Rounded from Free Tennis 0.4.8:
 * singles width 823.0 cm, length 2377.4 cm,
 * net center 91.4 cm, net/pole height 107.0 cm.
 */
#define COURT_HALF_W_Q3       FT_CM(412)
#define COURT_HALF_L_Q3       FT_CM(1189)
#define COURT_SERVICE_Z_Q3    FT_CM(594)
#define NET_HEIGHT_CENTER_Q3  FT_CM(91)
#define NET_HEIGHT_BORDER_Q3  FT_CM(107)
#define NET_POLE_X_Q3         FT_CM(503)

/* Free Tennis's non-court collision boundaries. */
#define WORLD_X_LIMIT_Q3 FT_CM(1060)
#define WORLD_Z_LIMIT_Q3 FT_CM(2289)

/* Give players a little runoff beyond the painted lines. */
#define PLAYER_X_LIMIT_Q3 FT_CM(500)
#define PLAYER_Z_LIMIT_Q3 FT_CM(1280)
