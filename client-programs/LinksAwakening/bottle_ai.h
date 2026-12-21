/* Spark wall-following: original four-direction state and nine-field corners. */
static u8 BottleSparkSolid(s16 x,s16 y){
    if(x<0 || x>=160 || y<0 || y>=128)return 1;
    u8 f=physics[(y>>4)*10+(x>>4)];
    if(f>=0x80 && f<0x8e){
        u8 q=((y&8)>>2)|((x&8)>>3);
        return !!(pgm_read_byte(dungeon_fine_collision+f-0x80)&(1<<q));
    }
    return f==1 || f==3 || f==4 || (f>=0x10 && f<0xa0) || (f>=0xd0 && f<0xd4) || f==255;
}
static void BottleSparkMove(Actor *e){
    static const s8 mx[4] PROGMEM={1,0,-1,0},my[4] PROGMEM={0,1,0,-1};
    if(e->dir&128)e->dir=0;
    else{e->x+=(s8)pgm_read_byte(mx+e->dir);e->y+=(s8)pgm_read_byte(my+e->dir);}
    if(e->frame)--e->frame;
    /* Open side passages can leave the 16-pixel sprite partly off-screen.
     * Entity coordinates wrap in a byte; collision probes remain signed. */
    s16 x=e->x>=240?(s8)e->x:e->x,y=e->y>=240?(s8)e->y:e->y;
    u8 mask=BottleSparkSolid(x+13,y+8) |
        (BottleSparkSolid(x+2,y+8)<<1) |
        (BottleSparkSolid(x+8,y+2)<<2) |
        (BottleSparkSolid(x+8,y+13)<<3);
    static const u8 ahead[4] PROGMEM={1,8,2,4};
    if(mask&pgm_read_byte(ahead+e->dir))e->dir=(e->dir+1)&3;
    else if(!e->frame){if(!mask)e->frame=9;}
    else if(e->frame==6)e->dir=(e->dir+3)&3;
}

/* Source palette controller: eleven-field steps with the intermediate level 2. */
static u8 BottleLightStep(u8 *darkness,u8 *timer,u8 target){
    if(!*timer)return 0;
    --*timer;u8 changed=0;
    if(*timer==1 && *darkness!=target){
        if(*darkness>target)*darkness-=*darkness&6?2:4;
        else *darkness+=*darkness&4?4:2;
        changed=1;
    }
    if(!*timer && *darkness!=target)*timer=11;
    return changed;
}
