#include <avr/pgmspace.h>
#include "TennisPhysics.h"
#include "TennisData.h"

/* Free Tennis 0.4.8 divides velocity/spin by these factors at a bounce:
 *
 *             spin       horizontal       vertical
 * Clay        2.63          2.80            1.62
 * Grass       3.50          1.55            1.60
 * Cement      2.36          2.00            1.50
 *
 * Store their reciprocals as Q8 multipliers so the runtime bounce is just
 * one multiply and shift per component.
 */
typedef struct {
    u8 spin_mul_q8;
    u8 xz_mul_q8;
    u8 y_mul_q8;
} SurfacePhysics;

static const SurfacePhysics surfacePhysics[TENNIS_SURFACE_COUNT] PROGMEM = {
    /* Cement */ {108,128,171},
    /* Grass  */ { 73,165,160},
    /* Clay   */ { 97, 91,158}
};

/* 980 cm/s^2, preserving the source value using fractional Q11 integration. */
#define GRAVITY_Q11 FT_ACC_FROM_CMSS(980)
#define BALL_STOP_VY_Q3 FT_VEL_FROM_CMS(120)

static TennisSurfaceId activeSurface;

static s16 mulQ8(s16 v, u8 m){
    return (s16)(((s32)v * m) >> 8);
}

/* Integrate Q11 acceleration into Q3 velocity without throwing away its
 * fractional part every frame. This keeps source gravity (2.177... Q3/frame^2)
 * much closer than simply rounding it to 2.
 */
static void addAccel(s16 *vel, s16 accel_q11, s16 *rem){
    s32 total = (s32)(*rem) + accel_q11;
    s16 whole = (s16)(total / 256L);
    *vel += whole;
    *rem = (s16)(total - (s32)whole * 256L);
}

static s16 abs16(s16 v){
    return v < 0 ? (s16)-v : v;
}

static s16 netHeightAtX(s16 x){
    s16 ax = abs16(x);
    if(ax >= NET_POLE_X_Q3){
        return 0; /* source game: beyond the poles there is no net collision */
    }

    /* Linear 91.4 -> 107 cm rise. Rounded geometry is adequate at Q3.
     * increment = |x| * 16cm / 503cm.
     */
    return (s16)(NET_HEIGHT_CENTER_Q3 + ((s32)ax * FT_CM(16)) / NET_POLE_X_Q3);
}

static void clearAccelRemainders(TennisBall *b){
    b->accel_rem.x = 0;
    b->accel_rem.y = 0;
    b->accel_rem.z = 0;
}

static void bounceGround(TennisBall *b){
    u8 sm = pgm_read_byte(&surfacePhysics[activeSurface].spin_mul_q8);
    u8 xm = pgm_read_byte(&surfacePhysics[activeSurface].xz_mul_q8);
    u8 ym = pgm_read_byte(&surfacePhysics[activeSurface].y_mul_q8);

    b->pos.y = 0;
    b->vel.x = mulQ8(b->vel.x, xm);
    b->vel.z = mulQ8(b->vel.z, xm);
    b->vel.y = (s16)-mulQ8(b->vel.y, ym);

    b->spin.x = mulQ8(b->spin.x, sm);
    b->spin.y = mulQ8(b->spin.y, sm);
    b->spin.z = mulQ8(b->spin.z, sm);
    clearAccelRemainders(b);

    if(b->bounces != 255) b->bounces++;

    if(b->bounces == 1){
        if(abs16(b->pos.x) <= COURT_HALF_W_Q3 &&
           abs16(b->pos.z) <= COURT_HALF_L_Q3){
            b->flags |= TENNIS_BALL_FIRST_BOUNCE_IN;
        }else{
            b->flags &= (u8)~TENNIS_BALL_FIRST_BOUNCE_IN;
        }
    }

    /* The desktop game turns the ball into BS_Still once post-bounce vertical
     * speed falls below 120 cm/s. Preserve that threshold.
     */
    if(b->vel.y < BALL_STOP_VY_Q3){
        b->vel.x = b->vel.y = b->vel.z = 0;
        b->spin.x = b->spin.y = b->spin.z = 0;
        b->flags |= TENNIS_BALL_STOPPED;
    }
}

static void bounceNet(TennisBall *b, s16 oldZ){
    /* Free Tennis uses x/8, y/4, -z/8 and clears spin after a net/wall hit. */
    b->vel.x /= 8;
    b->vel.y /= 4;
    b->vel.z = (s16)-(b->vel.z / 8);
    b->spin.x = b->spin.y = b->spin.z = 0;
    clearAccelRemainders(b);

    b->pos.z = (oldZ > 0) ? FT_CM(2) : FT_CM(-2);
    b->flags |= TENNIS_BALL_HIT_NET;
    /* Ground-bounce count deliberately excludes net contacts. */
}

static void bounceWorldZ(TennisBall *b){
    /* Same wall attenuation used by Free Tennis. */
    b->vel.x /= 8;
    b->vel.y /= 4;
    b->vel.z = (s16)-(b->vel.z / 8);
    b->spin.x = b->spin.y = b->spin.z = 0;
    clearAccelRemainders(b);
}

void TennisPhysics_Init(void){
    activeSurface = TENNIS_SURFACE_CEMENT;
}

void TennisPhysics_SetSurface(TennisSurfaceId surface){
    if(surface < TENNIS_SURFACE_COUNT) activeSurface = surface;
}

TennisSurfaceId TennisPhysics_GetSurface(void){
    return activeSurface;
}

void TennisPhysics_CycleSurface(void){
    activeSurface = (TennisSurfaceId)((activeSurface + 1) % TENNIS_SURFACE_COUNT);
}

void TennisPhysics_LaunchTestBall(TennisBall *b, TennisSpinKind spinKind){
    /* A diagonal near-court rally ball. Values are deliberately in the range
     * used by Free Tennis player data rather than chosen in pixels/frame.
     */
    b->pos.x = FT_CM(-170);
    b->pos.y = FT_CM(85);
    b->pos.z = FT_CM(1050);

    b->vel.x = FT_VEL_FROM_CMS(280);
    b->vel.y = FT_VEL_FROM_CMS(760);
    b->vel.z = FT_VEL_FROM_CMS(-2350);

    if(spinKind == TENNIS_SPIN_TOPSPIN){
        /* Topspin adds downward acceleration and opposes horizontal travel. */
        b->spin.x = FT_ACC_FROM_CMSS(80);
        b->spin.y = FT_ACC_FROM_CMSS(700);
        b->spin.z = FT_ACC_FROM_CMSS(-690);
    }else if(spinKind == TENNIS_SPIN_BACKSPIN){
        b->spin.x = FT_ACC_FROM_CMSS(-45);
        b->spin.y = FT_ACC_FROM_CMSS(-405);
        b->spin.z = FT_ACC_FROM_CMSS(400);
    }else{
        b->spin.x = b->spin.y = b->spin.z = 0;
    }

    clearAccelRemainders(b);
    b->bounces = 0;
    b->flags = 0;
}

static void addFrameAccel(TennisBall *b, u16 frac_q8){
    /* frac_q8 is 0..256 of one 60 Hz frame. */
    s16 ax = (s16)(((s32)-b->spin.x * frac_q8) / 256L);
    s16 ay = (s16)(((s32)(-b->spin.y - GRAVITY_Q11) * frac_q8) / 256L);
    s16 az = (s16)(((s32)-b->spin.z * frac_q8) / 256L);
    addAccel(&b->vel.x, ax, &b->accel_rem.x);
    addAccel(&b->vel.y, ay, &b->accel_rem.y);
    addAccel(&b->vel.z, az, &b->accel_rem.z);
}

static u16 crossingFracQ8(s16 from, s16 to, s16 target){
    s32 den = (s32)to - from;
    s32 num;
    if(den == 0) return 256;
    num = ((s32)target - from) * 256L;
    num /= den;
    if(num < 0) return 0;
    if(num > 256) return 256;
    return (u16)num;
}

static s16 lerpQ8(s16 a, s16 b, u16 frac_q8){
    return (s16)(a + (((s32)b - a) * frac_q8) / 256L);
}


/* Solve velocity for the current impact point -> desired ground bounce using
 * the same discrete integration order as UpdateBall(): position advances by
 * velocity, then acceleration changes velocity.  This avoids sqrt/trig and
 * makes identical input deterministic on AVR.
 */
static s16 solveInitialVelocity(s16 delta_q3, s16 accel_q11, u8 frames){
    s32 accelTravel;
    if(frames < 2) frames = 2;
    accelTravel = ((s32)accel_q11 * frames * (frames - 1)) / (2L * 256L);
    return (s16)(((s32)delta_q3 - accelTravel) / frames);
}

void TennisPhysics_StrikeToTarget(TennisBall *b, s16 targetX, s16 targetZ,
                                  u8 travelFrames, s16 spinY_cmss,
                                  s16 spinZ_cmss){
    s16 ay_q11 = (s16)(-FT_ACC_FROM_CMSS(spinY_cmss) - GRAVITY_Q11);
    s16 az_q11 = (s16)(-FT_ACC_FROM_CMSS(spinZ_cmss));

    b->vel.x = solveInitialVelocity((s16)(targetX - b->pos.x), 0, travelFrames);
    b->vel.y = solveInitialVelocity((s16)-b->pos.y, ay_q11, travelFrames);
    b->vel.z = solveInitialVelocity((s16)(targetZ - b->pos.z), az_q11, travelFrames);

    b->spin.x = 0;
    b->spin.y = FT_ACC_FROM_CMSS(spinY_cmss);
    b->spin.z = FT_ACC_FROM_CMSS(spinZ_cmss);
    clearAccelRemainders(b);
    b->bounces = 0;
    b->flags = 0;
}

void TennisPhysics_UpdateBall(TennisBall *b){
    s16 oldX,oldY,oldZ;
    s16 newX,newY,newZ;
    u8 crossesNet;
    u8 crossesGround;
    u16 netFrac = 256;
    u16 groundFrac = 256;

    if(b->flags & TENNIS_BALL_STOPPED) return;

    oldX = b->pos.x;
    oldY = b->pos.y;
    oldZ = b->pos.z;

    newX = (s16)(oldX + b->vel.x);
    newY = (s16)(oldY + b->vel.y);
    newZ = (s16)(oldZ + b->vel.z);

    crossesNet = (u8)((oldZ > 0 && newZ <= 0) || (oldZ < 0 && newZ >= 0));
    crossesGround = (u8)(oldY > 0 && newY <= 0 && b->vel.y < 0);

    if(crossesNet) netFrac = crossingFracQ8(oldZ,newZ,0);
    if(crossesGround) groundFrac = crossingFracQ8(oldY,newY,0);

    /* Resolve whichever collision happens first inside this frame. The source
     * desktop version solves exact event times; Q8 sub-frame interpolation
     * keeps bounce locations/in-out decisions accurate without floats.
     */
    if(crossesGround && groundFrac < netFrac){
        b->pos.x = lerpQ8(oldX,newX,groundFrac);
        b->pos.y = 0;
        b->pos.z = lerpQ8(oldZ,newZ,groundFrac);
        addFrameAccel(b,groundFrac);
        bounceGround(b);
        return;
    }

    if(crossesNet){
        s16 xAtNet = lerpQ8(oldX,newX,netFrac);
        s16 yAtNet = lerpQ8(oldY,newY,netFrac);
        if(yAtNet >= 0 && yAtNet <= netHeightAtX(xAtNet)){
            b->pos.x = xAtNet;
            b->pos.y = yAtNet;
            b->pos.z = 0;
            addFrameAccel(b,netFrac);
            bounceNet(b,oldZ);
            return;
        }
    }

    if(crossesGround){
        b->pos.x = lerpQ8(oldX,newX,groundFrac);
        b->pos.y = 0;
        b->pos.z = lerpQ8(oldZ,newZ,groundFrac);
        addFrameAccel(b,groundFrac);
        bounceGround(b);
        return;
    }

    b->pos.x = newX;
    b->pos.y = newY;
    b->pos.z = newZ;
    addFrameAccel(b,256);

    /* Preserve Free Tennis's distant arena-wall behavior for shots that run
     * far past the baseline. X has no modeled wall in the source update path.
     */
    if(b->pos.z < -WORLD_Z_LIMIT_Q3){
        b->pos.z = -WORLD_Z_LIMIT_Q3;
        bounceWorldZ(b);
    }else if(b->pos.z > WORLD_Z_LIMIT_Q3){
        b->pos.z = WORLD_Z_LIMIT_Q3;
        bounceWorldZ(b);
    }
}
