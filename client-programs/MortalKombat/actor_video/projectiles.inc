/* Small independent shots reuse SFA2's SPI blitter and buffer history. */
static u8 shot_bounds[2][2],old_shot_bounds[2][2][2];
static u8 old_shot_y[2][2];
static u8 shot_damage;
static u8 ShotTop(u8 kind){
    /* Native sprite tops, including padding inside the 32x16 cache. */
    static const u8 tops[10] PROGMEM={62,62,62,65,70,62,58,62,62,62};
    return pgm_read_byte(tops+kind);
}
volatile s8 mk_draw_air[2];
static s16 __attribute__((noinline)) SpearHand(u8 i){return (s16)(mk_x[i]&254)+(mk_projectile_flip[i]?8:40);}
static void ProjectilePrepare(void){
    shot_damage=mk_projectile[0]|mk_projectile[1]|old_shot_bounds[back-61][0][1]|old_shot_bounds[back-61][1][1];
    for(u8 i=0;i<2;i++){
        shot_bounds[i][0]=shot_bounds[i][1]=0;
        if(mk_projectile[i]){
            s16 l=mk_projectile_x[i]&~1,r=l+32;
            if(mk_projectile[i]==7){s16 hand=SpearHand(i);if(hand<l)l=hand;if(hand>r)r=hand;}
            l&=~1;r=(r+1)&~1;
            l=l<0?0:l>160?160:l;r=r<0?0:r>160?160:r;
            shot_bounds[i][0]=l;shot_bounds[i][1]=r;
        }
    }
}
static void ProjectileBounds(u8 *lo,u8 *hi){
    if(line<62||line>=86)return;
    if(!shot_damage)return;
    for(u8 i=0;i<2;i++)for(u8 old=0;old<2;old++){
        u8 top=old?old_shot_y[back-61][i]:ShotTop(mk_projectile[i]);
        if(line<top||line>=top+16)continue;
        u8 *b=old?old_shot_bounds[back-61][i]:shot_bounds[i];
        if(b[0]==b[1])continue;
        s16 delta=old?scroll_delta:0;
        Damage(lo,hi,(s16)b[0]+delta,(s16)b[1]+delta);
    }
}
static void __attribute__((noinline)) ProjectileBlit(u8 lo,u8 hi){
    if(line<62||line>=86)return;
    for(u8 i=0;i<2;i++)if(mk_projectile[i]){
        u8 top=ShotTop(mk_projectile[i]);if(line<top||line>=top+16)continue;
        s16 x=mk_projectile_x[i]&~1;
        if(mk_projectile[i]==7&&line==69){
            s16 hand=SpearHand(i),tail=x+(mk_projectile_flip[i]?32:0);
            /* Do not trail rope backward through the caster while the spear
               is still leaving the hand, especially in the mirrored pose. */
            s16 l=mk_projectile_flip[i]?tail:hand,r=mk_projectile_flip[i]?hand:tail;
            if(l<lo)l=lo;if(r>hi)r=hi;
            for(s16 p=l;p<r;p++){u8 *dst=&row[(p-lo)/2];if(p&1)*dst=(*dst&240)|8;else *dst=(*dst&15)|128;}
        }
        s16 l=x>lo?x:lo,r=x+32<hi?x+32:hi;
        if(r>l){
            u8 kind=mk_projectile[i]-1;
            u32 a=kind>=7?MK_BOSS_SHOTS+(u16)(kind-7)*1024UL:MK_SHOT_OFFSETS_AT(kind)+((mk_projectile_age[i]>>2)&1)*256;
            a+=(u16)mk_projectile_flip[i]*512+(u16)(line-top)*16+(l-x)/2;
            WalkSpiBlit(a>>16,(u16)a,row+(l-lo)/2,(r-l)/2);
        }
    }
}
