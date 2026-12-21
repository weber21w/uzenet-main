/* ROM $b144/$b17f/$8003. A piercing shot keeps flying after normal damage;
 * it does not turn an ordinary damageable enemy into a one-hit kill. */
#if !GAUNTLET_TAS_COMPAT
extern u8 ShotFlags(u8 kind);
#else
u8 __attribute__((noinline)) ShotFlags(u8 kind){
    if(kind>=76)return 0;
    u8 flags=SpiRamReadU8(1,(u16)SPECIAL_BANK+2093+(kind>>1));
    if(kind&1)flags>>=4;
    return flags&7;
}
#endif
#if GAUNTLET_TAS_COMPAT
static void EraseObject(u8 slot);
#else
extern void EraseObject(u8 slot);
#endif
#if !GAUNTLET_TAS_COMPAT
extern u8 ProjectileImpact(u8 object,u8 amount,u8 flags,u8 who);
#else
/* Result: 0 passes through, 1 ends the shot, 2 penetrates, 3 reflects. */
static u8 __attribute__((noinline,used)) ProjectileImpact(u8 object,u8 amount,u8 flags,u8 who){
    u8 slot=object-1,kind=NesRead(0x400+slot),properties=ShotFlags(kind);
    if(!(properties&1))return 0;
    Monster m;Get(slot,&m);
    if(m.kind>=18&&m.kind<28&&(m.hp&128))return 0;
    if(properties&2){
        GameSound(SFX_SHOT_HIT);
        if(m.kind)Damage(slot,&m,amount);
        else if(kind==4||kind==5)Reveal(object,amount);
        else {
            if(kind==51||(kind>=61&&kind<70)){
                u8 hero=who==1?other.character:player_class;
                u8 upgrades=who==1?other.upgrades:player_upgrades;
                bomb_class=who==2?4:hero|((upgrades&8)>>1);
                bomb_cursor=0;NesWrite(0x86,0);NesWrite(4,who==2?68:68|hero|(upgrades&8));
            }
            EraseObject(slot);
        }
        return flags&16?2:1;
    }
    if((flags&16)&&!(properties&4)&&kind!=24){
        if(m.kind)Remove(slot,&m);else EraseObject(slot);
        return 2;
    }
    return flags&4?3:1;
}

#endif
