#pragma once
#include "party_state.h"

typedef struct {
    uint16_t depth_tenths,width;
    uint32_t speed_q8;
    uint8_t bottom,optional;
    uint8_t speed[5]; /* authoritative original RS; Q8 remains a display/test mirror */
} OregonRiverGeometry;
typedef struct { uint16_t item[7]; uint8_t drowned_mask; } OregonRiverLoss;
enum {
    OT_RIVER_SUCCESS,OT_RIVER_MUD_SAFE,OT_RIVER_MUD_STUCK,OT_RIVER_ROUGH_SAFE,
    OT_RIVER_ROUGH_LOSS,OT_RIVER_ROUGH_NO_LOSS,OT_RIVER_WET,OT_RIVER_DEEP_LOSS,
    OT_RIVER_TOO_SHALLOW,OT_RIVER_FLOAT_SAFE,OT_RIVER_FLOAT_LOSS,
    OT_RIVER_FERRY_CLOSED,OT_RIVER_FERRY_SAFE,OT_RIVER_FERRY_LOSS,OT_RIVER_FERRY_NO_LOSS
};
typedef struct { OregonRiverLoss loss; uint8_t message; } OregonRiverOutcome;

uint8_t OregonRiverMeasure(const OregonPartyState *p,OregonRiverGeometry *g);
/* guide is the original IX divisor: 1 normally, 5 with a Shoshoni guide. */
uint8_t OregonRiverFord(OregonPartyState *p,const OregonRiverGeometry *g,uint8_t guide,OregonRiverOutcome *out);
uint8_t OregonRiverFloat(OregonPartyState *p,const OregonRiverGeometry *g,uint8_t guide,OregonRiverOutcome *out);
/* Called after accepting the offer; waiting days are chosen before acceptance. */
uint8_t OregonRiverFerry(OregonPartyState *p,const OregonRiverGeometry *g,uint8_t days,OregonRiverOutcome *out);
uint8_t OregonRiverHasLoss(const OregonRiverLoss *loss);

/* CROSS.LIB: 53 right-bank strokes, followed by 61 left-bank strokes on a
 * successful crossing, or 22 recovery strokes for a failed ford. The source
 * also calculates two random coordinates per bank stroke (three for recovery).
 * Those assignments share the gameplay RNG even though 50100 is never called. */
typedef struct {
    uint8_t x1,y1,x2,y2,color,random_x,random_y;
} OregonRiverStroke;
uint8_t OregonRiverAnimationStep(OregonPartyState *p,uint8_t method,uint8_t lost,
                                uint8_t step,OregonRiverStroke *stroke);
