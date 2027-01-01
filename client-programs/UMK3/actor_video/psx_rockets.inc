/* Sektor's MKZAP rockets in the shared projectile slot. He never owns a frozen
 * copy, so that record holds his rocket: x/y are its signed 16.16 velocity,
 * picture its Y fraction, death 0 straight, 1 homing, 2 homing and spent. Its
 * age stays zero, which keeps the copy drawing and timers out of the way. */
static void RocketStart(u8 i){
    MkClone *c=mk_clone+i;u8 homing=mk_strike_kind[i];
    s32 v=homing?0x4ccccL:mk_reaction[1-i]?0x59999L:0x33333L;
    c->x=mk_projectile_flip[i]?-v:v;c->y=0;
    c->picture=mk_jump_fraction[i];c->death=homing;
    AudioHit(MK_ROCKET_FIRE_SFX+homing,i);
}
/* MKUTIL get_rough_hypotenuse. */
static __attribute__((noinline)) s32 RocketLength(const s32 *d){
    s32 a=d[0],b=d[1];if(a<0)a=-a;if(b<0)b=-b;
    return a>b?a+(b>>1):b+(a>>1);
}
/* Both native hunting loops truncate the rough hypotenuse to an integer
   before dividing each signed component. Exact coincidence stays still. */
static __attribute__((noinline)) void UnitVector(s32 *d){
    s16 scale=RocketLength(d)>>16;if(!scale)scale=1;
    for(u8 k=0;k<2;k++)d[k]/=scale;
}
SIZE_TUNED("no-tree-vrp") static __attribute__((noinline)) void RocketStep(u8 i){
    MkClone *c=(MkClone *)mk_clone+i;u8 age=mk_projectile_age[i];
    mk_projectile_flip[i]=c->x<=0;
    if(!c->death){
        /* rocket1_flight_call: one sixteenth faster after every sleep. */
        if(age<2)return;
        s32 v=c->x;v+=v>>4;
        if(v>0xb3333L)v=0xb3333L;else if(v<-0xb3333L)v=-0xb3333L;
        c->x=v;return;
    }
    /* rocket_routines: eight sleeps level, sixteen rising, then rocket_hunt
       for 128 more unless it arrives. */
    if(age<26){if(age>=10&&age<25)c->y-=0x8800;return;}
    s32 d[2]={PsxRootX(1-i)-mk_projectile_x[i],PsxRootY(1-i)-mk_projectile_y[i]+54};
    if(age>=154||RocketLength(d)<6){c->death=2;return;}
    s32 *v=&c->x;
    d[0]*=0x33333L;d[1]*=0x33333L;
    for(u8 pass=0;pass<2;pass++){
        UnitVector(d);
        for(u8 k=0;k<2;k++){
            if(pass)v[k]=d[k]*5;else d[k]+=v[k]-(v[k]>>4);
        }
    }
}
static void RocketClimb(u8 i){
    MkClone *c=(MkClone *)mk_clone+i;
    s32 q=c->picture+c->y;mk_projectile_y[i]+=q>>16;c->picture=q;
}
/* point_rocket: straight up to level in four steps, then the same downward. */
SIZE_TUNED("no-forward-propagate") static __attribute__((noinline)) u8 RocketPicture(u8 i){
    MkClone *c=(MkClone *)mk_clone+i;u8 age=mk_projectile_age[i];
    s16 x=c->x>>8,y=c->y>>8;u8 part=0;
    if(y>0)part=4;else y=-y;
    if(x<0)x=-x;
    if(y<x*7/2){part++;if(y<x){part++;if(x>y*7/2)part++;}}
    if(c->death)age/=3;
    return part*2+(age&1);
}
