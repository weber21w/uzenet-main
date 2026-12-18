#pragma once
#include <stdint.h>

/*
 * Pass 223: fixed-point car physics.
 *
 * The motion core is a faithful port of R.C. Pro-Am (NES, Rev A) player
 * physics from disasm/traditional/rcproam_rev_a.asm:
 *   ReadControllers_9E30            16-phase steering ramp (1,2,1,2.. per frame)
 *   PlayerCar_UpdateSpeed_B81C      8.8 speed toward class x engine target
 *   PlayerSteering_UpdateImpulse_B8ED  phase delta -> signed heading impulse
 *   CarHeading_ApplySteeringAndKick_B90A
 *   PlayerCar_SlipSetup_B6FE / CarSlip_UpdateCore_B731   powerslide
 *   CarMotion_BuildForwardVector_B948 / AddPolarVector_B95D (FC00 table)
 *   CarRecoil_ApplyVector_B92A, CarPosition_Integrate_B7A0
 *   TrackCollision_ResolveImpact_A247 / HardImpact_A2F9
 * The default RCF1 handling softens steering, initial acceleration and grip
 * for the faster renderer. RCP_NES_HANDLING=1 retains the original constants
 * and steering cadence for the original-ROM comparison tools.
 *
 * What is new (the NES used per-section track geometry instead):
 *   - positions are track pixels (8.8), scaled by RCP_MOTION_SCALE;
 *   - surfaces come from a per-tile 4x4-pixel table (road/kerb/sand/grass/wall)
 *     sampled at the car's left and right sides each frame;
 *   - kerbs add mild rolling resistance; sand/grass lower speed and grip;
 *     unequal side grip adds tire scrub without steering the body;
 *   - walls are solid; contacts feed the original ResolveImpact response.
 *
 * Heading: 8-bit, 0 = +Y (down the map), 0x40 = -X, 0x80 = -Y, 0xC0 = +X
 * (clockwise on screen, exactly the NES vector convention).
 */

#define RCP_SURF_ROAD  0u
#define RCP_SURF_KERB  1u
#define RCP_SURF_SAND  2u
#define RCP_SURF_GRASS 3u
#define RCP_SURF_WALL  4u

#ifndef RCP_NES_HANDLING
#define RCP_NES_HANDLING 0
#endif

/* World->pixel scale for NES motion deltas, in 1/16ths. The NES integrates
 * component*16 per frame in world units; our track draws the road at about
 * 0.7 px per NES world unit, so 11/16 keeps NES speed relative to road width. */
#ifndef RCP_MOTION_SCALE
#define RCP_MOTION_SCALE 11
#endif

typedef struct {
    /* position: 16-bit pixels + 8-bit fraction (centre of the car) */
    uint8_t  x_frac, y_frac;
    uint16_t x, y;
    uint8_t  heading;        /* physical heading (CarPhysicalHeading_05CC) */
    uint8_t  speed_frac;     /* CarSpeedFraction_05D8 */
    uint8_t  speed;          /* CarSpeedInteger_05DC */
    uint8_t  slip_frac;      /* CarSlipFraction_05E4 */
    int8_t   slip;           /* CarLateralSlip_05E8 */
    int8_t   kick;           /* CarSteeringKick_05F4 */
    uint8_t  recoil_mag;     /* CarRecoilMagnitude_05EC */
    uint8_t  recoil_angle;   /* CarRecoilAngle_05F0 */
    uint8_t  steer_phase;    /* $2B low nibble */
    uint8_t  prev_phase;     /* $03FF */
    uint8_t  target_speed;   /* AICarTargetSpeed_0604 (player copy) */
    /* Pass233: bounded surface IDs and booleans share two bytes. This saves
     * 16 bytes across four cars without changing the motion arithmetic or
     * the per-car map cache (which avoids extra SPI reads). */
    uint8_t  surf_left:3, surf_right:3; /* surfaces under each side, 0..4 */
    uint8_t  map_ok:1;
    uint8_t  contact:1;      /* nonzero on a frame with a wall contact */
    uint8_t  hard_hit:1;     /* nonzero on a frame with a hard impact */
    uint8_t  skid:1;         /* |slip| >= 0x18 this frame (NES skid SFX gate) */
    /* Pass224: 4x4-tile window of the track map around the car, read from
     * SPI RAM in safe foreground windows; physics probes stay inside it. */
    uint8_t  map_ox, map_oy;
    uint8_t  map_cache[16];
    /* Pass225: last frame's motion vector (forward + recoil) in NES vector
     * units (|v| ~ speed); car-to-car impulses work on it. */
    int8_t   vx, vy;
} RcpCar;

typedef struct {
    uint8_t vehicle_class:2; /* VehicleClass_03F9, 0..2 */
    uint8_t tire_level:3;    /* TireUpgradeLevel_0453, 0..4 */
    uint8_t accel_level:3;   /* AccelerationUpgradeLevel_0454, 0..4 */
    uint8_t engine_level:3;  /* EngineUpgradeLevel_0455, 0..4 */
} RcpCarSetup;

#define RCP_IN_LEFT     0x01u
#define RCP_IN_RIGHT    0x02u
#define RCP_IN_THROTTLE 0x04u

void    RcpCarInit(RcpCar *c,uint16_t x,uint16_t y,uint8_t heading);
/* One 60 Hz update of a car driven by pad-style input (RCP_IN_*). The same
 * entry serves the player and AI opponents: AI produces the same inputs a
 * player would, so opponents slide, scrub and crash with identical physics.
 * frame = global frame counter (steering ramp pattern). */
void    RcpCarUpdate(RcpCar *c,const RcpCarSetup *s,uint8_t input,uint8_t frame);
/* Pass225 helpers for AI and car-to-car contact. */
/* Unit-ish vector for an NES heading: |v| = 127 (FC00 row 0xF0). */
void    RcpPolar(uint8_t angle,int8_t *dx,int8_t *dy);
/* NES heading of a vector (inverse of RcpPolar), 8-bit. */
uint8_t RcpAtan2(int16_t dx,int16_t dy);
/* Wall-safe push by a signed 8.8 pixel offset (no impact response). */
void    RcpCarNudge(RcpCar *c,int16_t ddx,int16_t ddy);
/* Surface under a track pixel, using the current car's map window (falls
 * back to a direct SPI read outside it). */
uint8_t RcpTrackSurface(uint16_t x,uint16_t y);
/* Sprite orientation 0..63 for car_orientations.h (0=N, 16=E, 32=S, 48=W). */
static inline uint8_t RcpCarOrientation(const RcpCar *c){
    return (uint8_t)((uint8_t)(c->heading+0x80u)>>2);
}
