/* Hardhat Beetle: source box 0, pit avoidance while walking, pit entry while
 * recoiling. Falling starts at the original underfoot sample (+7,+9), before
 * horizontal/vertical wall rollback. The caller handles the falling state. */
static u8 BottleBeetleWall(s16 x,s16 y,u8 recoil){
    if(x<0 || x>=160 || y<0 || y>=128)return 1;
    u8 f=BEETLE_PHYSICS(x,y);
    if(f>=0x7c && f<0x90){if(f<0x80)f+=4;return BEETLE_FINE(f,x,y);}
    if(f==0x50 || f==0x51 || f==0x0b)return !recoil;
    return f==1 || f==3 || f==4 || (f>=0x10 && f<0xa0) || (f>=0xd0 && f<0xd4) || f==255;
}
static u8 BottleBeetleCollision(BottleBeetleMotion *e,u8 oldx,u8 oldy,u8 recoil,u8 *fall){
    s16 x=(s16)e->x+7,y=(s16)e->y+9;*fall=0;
    if(recoil && x<160 && y<128){u8 f=BEETLE_PHYSICS(x,y);if(f==0x50 || f==0x51)*fall=1;}
    u8 mask=0;
    if(e->vx && BottleBeetleWall((s16)e->x+(e->vx<0?2:13),(s16)e->y+8,recoil)){
        mask=e->vx<0?2:1;e->x=oldx;
    }
    if(e->vy && BottleBeetleWall((s16)e->x+8,(s16)e->y+(e->vy<0?2:13),recoil)){
        mask|=e->vy<0?4:8;e->y=oldy;
    }
    return mask;
}
