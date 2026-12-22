/* Shared byte layout for disposable prediction and its AVR leaf routines. */
#ifndef JOUST_PREDICTION_FIELDS_H
#define JOUST_PREDICTION_FIELDS_H
#define PM_xlo 0
#define PM_x 1
#define PM_ylo 2
#define PM_y 3
#define PM_xv 4
#define PM_yvlo 5
#define PM_yvhi 6
#define PM_direction 7
#define PM_air 8
#define PM_fire 9
#define PM_joydelay 10
#define PM_last_fire 11
#define PM_current_fire 12
#define PM_skid 13
#define PM_charge 14
#define PM_foot_timer 15
#define PM_foot 16
#define PM_animation 17
#define PM_skip 18
#define JOUST_PREVIEW_FIELDS(X) X(xlo,PM_xlo) \
 X(x,PM_x) \
 X(ylo,PM_ylo) \
 X(y,PM_y) \
 X(xv,PM_xv) \
 X(yvlo,PM_yvlo) \
 X(yvhi,PM_yvhi) \
 X(direction,PM_direction) \
 X(air,PM_air) \
 X(fire,PM_fire) \
 X(joydelay,PM_joydelay) \
 X(last_fire,PM_last_fire) \
 X(current_fire,PM_current_fire) \
 X(skid,PM_skid) \
 X(charge,PM_charge) \
 X(foot_timer,PM_foot_timer) \
 X(foot,PM_foot) \
 X(animation,PM_animation) \
 X(skip,PM_skip)
#define PC_px 0
#define PC_py 1
#define PC_flags 2
#define PC_x 3
#define PC_y 4
#define PC_overlap 5
#define PC_uncertain 6
#define JOUST_PREVIEW_COLLISION_FIELDS(X) X(px,PC_px) \
 X(py,PC_py) \
 X(flags,PC_flags) \
 X(x,PC_x) \
 X(y,PC_y) \
 X(overlap,PC_overlap) \
 X(uncertain,PC_uncertain)
#endif
