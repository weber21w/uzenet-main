/* Dragon heads: NES $ae8e/$c802. Head identity/state remains in the
 * original uncached $0180/$0187 arrays, so snapshots include it. */
#if !GAUNTLET_C_REFERENCE
extern u8 DragonRead(u8 address);
extern void DragonWrite(u8 address,u8 value);
extern u8 DragonIndex(u8 slot);
extern u8 DragonDamage(u8 slot);
extern void DragonReset(u8 slot);
extern void Dragon(u8 slot,Monster *m);
#else
static u8 DragonRead(u8 address){return SpiRamReadU8(1,(u16)LEVEL_NES_RAM+0x100+address);}
static void DragonWrite(u8 address,u8 value){SpiRamWriteU8(1,(u16)LEVEL_NES_RAM+0x100+address,value);}
static u8 DragonIndex(u8 slot){
    u8 i=0;while(i<3&&DragonRead(0x80+i)!=slot)++i;return i;
}
u8 DragonDamage(u8 slot){
    u8 i=DragonIndex(slot);if(i==3)return 0;
    u8 state=DragonRead(0x87+i);
    if(!(state&248))DragonWrite(0x87+i,state|8);
    return (state&248)<16;
}
void DragonReset(u8 slot){
    u8 i=DragonIndex(slot);if(i<3)DragonWrite(0x87+i,DragonRead(0x87+i)&7);
}
#endif
#if !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
/* The assembly removal path is the caller in normal builds. */
static void DragonRemove(u8 slot) __attribute__((used,noinline));
asm(".global DragonRemove");
#endif
static void DragonRemove(u8 slot){
    u8 i=DragonIndex(slot);if(i<3)DragonWrite(0x80+i,128);
    for(i=0;i<FIREBALL_COUNT;++i){
        Shot s;FireballGet(i,&s);if(s.life==slot+1){s.life=0;FireballPut(i,&s);}
    }
}
#if GAUNTLET_C_REFERENCE
/* Velocity has signed integer bits at the bottom and six fraction bits at
 * the top. This is the ROM's seven-step division, including byte wrapping. */
static void DragonAim(u8 i,Monster *m){
    u8 py=player_py>>1,my=m->y*4;
    u8 ay=py>my?py-my:1;
    s8 sx=(u8)(player_px>>1)-m->x*4;
    u8 ax=sx<0?-sx:sx;
    u16 denominator=(u16)(ax>=ay?ax:ay)<<8;
    u16 remainder=(u16)(ax>=ay?ay:ax)<<8;
    u8 ratio=0,bit=1;
    for(u8 n=0;n<7;++n){
        if(remainder>=denominator){remainder-=denominator;ratio|=bit;}
        denominator>>=1;bit=bit==1?128:bit>>1;
    }
    u8 vx,vy;
    if(ax>=ay){vx=sx<0?254:1;vy=ratio;}
    else {u16 negative=(ratio^252)+4;vx=sx<0?((negative&252)|(((ratio^3)+(negative>>8))&3)):ratio;vy=1;}
    LobWrite(0x57+i,vx);LobWrite(0x5b+i,vy);
}
static void Dragon(u8 slot,Monster *m){
    u8 i=DragonIndex(slot);if(i==3)return;
    u8 state=DragonRead(0x87+i),direction=state&7,phase=state&248;
    if(phase){
        if((phase&128)||phase==8){
            u8 x=(u8)((player_px>>1)-m->x*4+32);
            if((u8)(player_py>>1)>=m->y*4&&x<72){
                /* The final two entries intentionally read the following
                 * instruction bytes ($a6,$76), as the original does. */
                static const u8 aim[18] PROGMEM={0,0,0,0,0,1,1,2,3,4,5,6,6,6,6,6,166,118};
                u8 desired=pgm_read_byte(aim+(x>>2));
                if(desired==direction){state=16|direction;DragonAim(i,m);}
                else {
                    direction+=desired<direction?-1:1;
                    if(direction>=7)direction=direction==7?6:0;
                    state=(state&120)|direction;
                }
            }else if(state&128){state=direction;m->due=128;}
            else {state=136|direction;m->due=16;}
        }else {
            for(s8 shot=FIREBALL_COUNT-1;shot>=0;--shot){
                Shot s;FireballGet(shot,&s);if(s.life)continue;
                phase+=8;
                if(phase>=80){state=8|direction;m->due=48;}
                else {
                    state=phase|direction;m->due=6;
                    s=(Shot){(u16)m->x*8+8,(u16)m->y*8+8,(u8)(128|i),slot+1};
                    /* NES preserves the slot's fractional position on reuse. */
                    FireballPut(shot,&s);GameSound(0x28);
                }
                break;
            }
        }
        DragonWrite(0x87+i,state);
    }
    m->direction=state;PutMotion(slot,m);
}

#endif
