/* Native overworld actors. Hiding Zol uses dir bits for direction/state/hops,
 * retaining the six-byte actor and keeping ordinary drops client-local. */
static void BuzzDamage(void){
    if(invincible)return;
    actors[0].hp=actors[0].hp>2?actors[0].hp-2:0;invincible=60;
}
/* Original enemy projectile recoil: 24 ticks, reverse speed /8, Z speed
   +16 with gravity 2 in 4-bit fractional units. Ordinary flight uses frame 0. */
static void ProjectileBounce(Actor *e,u8 shield){e->dir^=1;e->frame=24;Sfx(shield?SFX_SHIELD:SFX_POKE);}
static u8 ProjectileRecoil(Actor *e){
    if(!e->frame)return 0;
    if(!--e->frame){e->hp=0;return 1;}
    if(!(e->frame&3)){
        s16 x=(s16)e->x+Dx(e->dir),y=(s16)e->y+Dy(e->dir);
        if(x>=0 && x<=144 && y>=0 && y<=112){e->x=x;e->y=y;}
    }
    return 1;
}
static u8 ProjectileY(Actor *e){
    s16 t=e->frame?24-e->frame:0,y=(s16)e->y-((t*(17-t))>>4);
    return y<0?0:y>112?112:y;
}
static u8 ProjectileGraphic(Actor *e){
    static const u8 spin[4] PROGMEM={3,0,2,1};
    return e->stun==10?CUKE_FIRST+35:59+(e->frame?pgm_read_byte(spin+(e->frame>>3)):e->dir);
}
static u8 Fish(Actor *e){
    /* Horizontal half-pixel swimming; one pixel/tick during a 48-tick jump.
       The high direction bit marks airborne/vulnerable, low bit faces left. */
    if(e->frame)--e->frame;
    if(!e->frame){e->dir^=128;e->frame=(e->dir&128)?48:80+((opening_tick+e->x)&127);Sfx(SFX_SPLASH);}
    if((e->dir&128) || !(opening_tick&1))if(!Move(e,(e->dir&1)?-1:1,0))e->dir^=1;
    return e->dir&128;
}
static void Flower(Actor *e,u8 assist,u8 oldx,u8 oldy){
    u8 giant=e->stun==124;
    if(!giant && e->frame)--e->frame;
    u8 own=0,x,y;
    if(attack){Sword(&x,&y);own=Near(x,y,e->x,e->y,giant?21:13);}
    if((giant?(attack==13 || assist):!e->frame) && (own || (assist && Near(assist_x,assist_y,e->x,e->y,giant?21:13)))){if(!giant)e->frame=20;Sfx(SFX_POKE);}
    if(Near(actors[0].x,actors[0].y,e->x,e->y,giant?20:12)){
        actors[0].x=oldx;actors[0].y=oldy;
        if(!invincible){BuzzDamage();Sfx(SFX_HURT);}
    }
}
/* A room owns six actor slots. Never steal a live enemy or a pending drop. */
static Actor *FreeActor(void){
    for(u8 i=0;i<6;++i){Actor *e=actors+i+1;
        if(i<entity_count && (e->hp || e->stun>=DROP_DELAY))continue;
        if(i==entity_count)++entity_count;
        return e;
    }
    return 0;
}
static void GiantFlower(Actor *e){
    if(e->frame)--e->frame;
    if(!e->frame){e->dir^=16;e->frame=(e->dir&16)?80:192;}
    if(!(e->dir&16) || e->frame!=74)return;
    s16 x=(s16)actors[0].x-e->x,y=(s16)actors[0].y-e->y;
    u8 d=(x<0)|((y<0)<<1);if(abs(x)*2>=abs(y))d|=4;if(abs(y)*2>=abs(x))d|=8;
    Actor *shot=FreeActor();if(shot)*shot=(Actor){e->x,e->y,d,1,125,0};
}
static u8 Seed(Actor *e,u8 assist){
    u8 hit=assist && Near(assist_x,assist_y,e->x,e->y,10),x,y;
    if(attack){Sword(&x,&y);hit|=Near(x,y,e->x,e->y,10);}
    if(hit){e->hp=e->dir=0;e->stun=DROP_POOF;e->frame=16;Sfx(SFX_HIT);return 0;}
    if((e->dir&12)==12?!(opening_tick&1):!(opening_tick&3))return 1;
    s16 nx=(s16)e->x+((e->dir&4)?((e->dir&1)?-1:1):0),ny=(s16)e->y+((e->dir&8)?((e->dir&2)?-1:1):0);
    if(nx<0 || nx>144 || ny<0 || ny>112){e->hp=e->stun=0;return 0;}
    e->x=nx;e->y=ny;return 1;
}
static void BuzzBlob(Actor *e,u8 assist){
    if((cut_time&128) && (cut_time&31)<16 && !(e->dir&8) && Near(cut_effect,SpiRamReadU8(1,POWDER_Y),e->x,e->y,13))e->dir|=8;
    if(e->frame)--e->frame;
    if(e->dir&4){if(!e->frame){e->dir&=~4;e->frame=48;}}
    else{
        if(!e->frame){e->dir=(e->dir&252)|((opening_tick+e->x+e->y)&3);e->frame=48+((opening_tick+e->x)&63);}
        if(!(opening_tick%3) && !Move(e,Dx(e->dir&3),Dy(e->dir&3)))e->dir^=1;
    }
    u8 own=0,x,y;
    if(attack){Sword(&x,&y);own=Near(x,y,e->x,e->y,13);}
    if(own || (assist && Near(assist_x,assist_y,e->x,e->y,13))){
        e->dir|=4;e->frame=64;
        if(own){attack=0;BuzzDamage();}
        Sfx(SFX_BUZZ);
    }
    if(!invincible && !jump_time && Near(actors[0].x,actors[0].y,e->x,e->y,12)){BuzzDamage();Sfx(SFX_HURT);}
}
static u8 ChaseDirection(Actor *e){
    s16 x=(s16)actors[0].x-e->x,y=(s16)actors[0].y-e->y;
    return abs(x)>abs(y)?(x>0?3:2):(y>0?0:1);
}
static u8 Ghini(Actor *e){
    /* Native quantized drift: X 3/4 pixel/tick, Y 1/2 pixel/tick.
       Low bits hold independent signs; bit 6 reserves hit recovery. */
    if(e->frame)--e->frame;
    if(e->dir&64){if(e->frame)return 0;e->dir&=3;}
    if(!e->frame){e->dir=(opening_tick+e->x+e->y)&3;e->frame=32+((opening_tick+e->x)&31);}
    if(e->x<32)e->dir&=~1;else if(e->x>=112)e->dir|=1;
    if(e->y<24)e->dir&=~2;else if(e->y>=80)e->dir|=2;
    if(opening_tick&3)e->x+=(e->dir&1)?-1:1;
    if(opening_tick&1)e->y+=(e->dir&2)?-1:1;
    return 1;
}
static u8 Leever(Actor *e){
    /* Low two bits: heading. Next two: hidden/emerging/chasing/burrowing.
       Bit 6 pauses the phase clock during the existing damage cooldown. */
    u8 state=(e->dir>>2)&3;
    if(e->frame)--e->frame;
    if(e->dir&64){if(e->frame)return 0;e->dir&=15;e->frame=112;}
    if(!e->frame){
        state=(state+1)&3;
        e->frame=state==0?48+((opening_tick+e->x)&31):state==2?112+((opening_tick+e->y)&63):31;
        e->dir=(state<<2)|(e->dir&3);
    }
    if(state==0 || state==2){
        if(!(opening_tick&15))e->dir=(state<<2)|ChaseDirection(e);
        if(!(opening_tick&1))Move(e,Dx(e->dir&3),Dy(e->dir&3));
    }
    return state==2;
}
static u8 LeeverGraphic(Actor *e){
    u8 state=(e->dir>>2)&3;
    return state==0?255:state==1?119+(e->frame<16):state==3?119+(e->frame>=16):121+((opening_tick>>2)&1);
}
static u8 Crow(Actor *e){
    /* State/heading share dir; no extra per-enemy SRAM or frame buffers. */
    u8 state=e->dir&3;
    if(e->frame)--e->frame;
    if(e->dir&64){if(e->frame)return 0;state=2;e->dir=(e->dir&28)|2;e->frame=48;}
    if(!state){
        if(abs((s16)actors[0].x-e->x)<24 && abs((s16)actors[0].y-e->y)<48){e->dir=1;e->frame=34;}
        return 0;
    }
    if(state==1){
        if(!(opening_tick&1) && e->y)--e->y;
        if(!e->frame){state=2;e->dir=2;e->frame=48;}
    }else{
        if(state==2 && !e->frame){state=3;e->dir=(e->dir&28)|3;}
        if(!(opening_tick&7))e->dir=state|((ChaseDirection(e)^(state==3))<<2);
        u8 direction=(e->dir>>2)&3;
        s16 x=(s16)e->x+Dx(direction)*2,y=(s16)e->y+Dy(direction)*2;
        if(x<0 || x>144 || y<0 || y>112){e->hp=e->stun=0;return 0;}
        e->x=x;e->y=y;
    }
    if(!(opening_tick&15) && !attack && !cut_time && !sfx_left[2])Sfx(SFX_FLAP);
    return 1;
}
static u8 Tektite(Actor *e){
    /* Low bits select diagonal signs, bits 2..4 select launch speed 16..23.
       Bit 7 is airborne; bit 6 reserves a recoil/damage cooldown. */
    if(e->frame)--e->frame;
    if(e->dir&64){if(e->frame)return 0;e->dir=0;}
    if(e->dir&128){
        if(!Move(e,(e->dir&1)?-1:1,0))e->dir^=1;
        if(!Move(e,0,(e->dir&2)?-1:1))e->dir^=2;
        if(!e->frame){e->dir&=3;e->frame=16+((opening_tick+e->x)&63);}
    }else if(!e->frame){
        u8 roll=opening_tick+e->x+e->y;
        e->dir=128|((roll&7)<<2)|((roll>>3)&3);
        if(roll&32)e->dir=(e->dir&252)|(actors[0].x<e->x?1:0)|(actors[0].y<e->y?2:0);
        e->frame=34+2*((e->dir>>2)&7);
    }
    return 1;
}
static void HurtTerrain(s16 x,s16 y){
    if(!opening_room || interior || exploration || invincible || jump_time || !actors[0].hp || x<0 || x>144 || y<0 || y>112)return;
    u16 at=SpiRamReadU16(1,0x7d00+(u16)world_room*2);if(at==65535)return;
    for(u8 n=0;n<10;++n){
        u8 cell=SpiRamReadU8(1,0x7d00+at+n);if(cell==255)return;
        if(cell==((y+8)>>4)*10+((x+3)>>4) || cell==((y+8)>>4)*10+((x+12)>>4) || cell==((y+15)>>4)*10+((x+3)>>4) || cell==((y+15)>>4)*10+((x+12)>>4)){
            --actors[0].hp;invincible=60;Sfx(SFX_HURT);return;
        }
    }
}
static u8 HidingZol(Actor *e){
    u8 state=(e->dir>>2)&7,hops=e->dir>>5;
    if(e->frame)--e->frame;
    if(!state){
        if(!e->frame && Near(actors[0].x,actors[0].y,e->x,e->y,32)){
            state=1;e->frame=32;hops=3+(opening_tick&3);
        }
    }else if(state==1){
        if(!e->frame){state=2;e->frame=16;Sfx(SFX_JUMP);}
    }else if(state==2){
        if(!e->frame){state=3;e->frame=32;}
    }else if(state==3){
        if(!e->frame){state=4;e->frame=16;}
        else if(!(opening_tick&1))Move(e,(e->frame&4)?1:-1,0);
    }else if(state==4){
        if(!e->frame){
            s16 dx=(s16)actors[0].x-e->x,dy=(s16)actors[0].y-e->y;
            e->dir=(e->dir&252)|(abs(dx)>abs(dy)?(dx>0?3:2):(dy>0?0:1));
            state=5;e->frame=24;Sfx(SFX_JUMP);
        }
    }else if(state==5){
        if(opening_tick&3)Move(e,Dx(e->dir&3),Dy(e->dir&3));
        if(!e->frame){
            if(hops)--hops;
            state=hops?4:6;e->frame=hops?32:48;
        }
    }else if(!e->frame){state=0;e->frame=80;}
    e->dir=(hops<<5)|(state<<2)|(e->dir&3);
    return state==4 || state==5;
}
static u8 HidingGraphic(Actor *e,u8 *y){
    u8 state=(e->dir>>2)&7;
    if(!state)return 255;
    if(state==2){
        u8 t=16-e->frame,lift=8+((s16)8*t-(s16)t*t)/16;
        *y=*y>lift?*y-lift:0;
    }
    if(state==5){u8 lift=(u16)e->frame*(24-e->frame)/16;*y=*y>lift?*y-lift:0;}
    if(state==1)return e->frame>16?113:112;
    if(state==6)return e->frame>32?111:e->frame>16?112:113;
    return state==5 && e->frame<12?112:111;
}
