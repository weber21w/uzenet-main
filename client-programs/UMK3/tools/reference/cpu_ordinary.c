/* GPL-3.0-or-later. MKDRONE d_elbow/d_knee/d_slam before first primitive. */
#include "cpu_ordinary.h"
uint8_t umk3_cpu_ordinary(uint8_t action,uint8_t airborne,uint8_t short_query,uint8_t boss){
    if(action==UMK3_AI_SLAM)return airborne||boss?UMK3_AI_RAPID_HIGH:UMK3_AI_SLAM;
    if(action!=UMK3_AI_ELBOW&&action!=UMK3_AI_KNEE)return UMK3_AI_INVALID;
    if(airborne)return UMK3_AI_RAPID_LOW;
    return action==UMK3_AI_ELBOW&&!short_query?UMK3_AI_ELBOW:UMK3_AI_KNEE;
}
