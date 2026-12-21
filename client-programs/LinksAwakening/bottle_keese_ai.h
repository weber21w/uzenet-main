/* Original resting/circling Keese, including shared contiguous sine tables.
 * Scheduler decrements timer before entry; animation observes the old state. */
#if defined(KEESE_BACKGROUND) && defined(KEESE_RANDOM)
typedef struct __attribute__((may_alias)) {u8 x,y,xf,yf;s8 vx,vy;u8 state,timer,angle;s8 spin;u8 turn,variant;} BottleKeeseMotion;
static void BottleKeeseStep(BottleKeeseMotion *e,u8 px,u8 py,u8 frame){
    u8 old=e->state;
    if(!old){
        s8 dx=px-e->x,dy=py-e->y;
        if(!e->timer && (u8)(dx+32)<64 && (u8)(dy+32)<64){
            u8 ax=dx<0?-(s16)dx:dx,ay=dy<0?-(s16)dy:dy;
            e->angle=ay>=ax?(dy<0?8:0):(dx<0?4:12);
            e->timer=(KEESE_RANDOM()&63)+80;e->spin=1;e->state=1;
        }
    }else{
        StalfosCoordinate(&e->x,&e->xf,e->vx);StalfosCoordinate(&e->y,&e->yf,e->vy);
        KEESE_BACKGROUND(e);
        if(!e->timer){e->timer=32;e->state=0;}
        else if(++e->turn>=10){
            static const s8 waves[20] PROGMEM={0,5,10,13,14,13,10,5,0,-5,-10,-13,-14,-13,-10,-5,0,5,10,13};
            e->turn=0;e->angle=(e->angle+e->spin)&15;
            e->vy=pgm_read_byte(waves+e->angle);e->vx=pgm_read_byte(waves+4+e->angle);
            if(!(KEESE_RANDOM()&31))e->spin=(KEESE_RANDOM()&2)-1;
        }
    }
    e->variant=old?(frame>>3)&1:0;
}
#endif
