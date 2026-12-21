/* Original ordered actor and terrain collision checks. */
static u16 PlayerObstructionReference(s16 x,s16 y){
    if(y<0||y>464)return 1;
    x&=511; /* NES horizontal coordinates wrap at 256 half-pixels. */
    /* Overlapping actors cannot share a single occupancy-map owner.
     * Use the NES column lists, which survive either actor moving away. */
    for(u8 col=0;col<3;++col){
        u8 slot=NesRead(0x100+(((x>>4)+col-1)&31));
        while(slot<128){
            u8 kind=NesRead(0x400+slot);
            if(slot>=2&&kind!=26&&(kind==3||(kind>18&&kind<=45))){
                u8 pos[3]={MovingX(slot,kind)>>2,NesRead(0x500+slot)>>2,kind};
                if(ActorOverlap(pos,x,y)&&!ActorOverlap(pos,player_px,player_py)){
                    u16 hit=kind==24||kind==25?1:256|(slot+1);
                    if((hit&256)&&x!=player_px&&y!=player_py)
                        hit=DiagonalTarget((s8)(x-player_px)>0?1:-1,y>player_py?1:-1);
                    return hit;
                }
            }
            slot=NesRead(0x380+slot);
        }
    }
    u8 left=x>>3,right=(x+15)>>3,top=y>>3,bottom=(y+15)>>3;
    u8 blocked[3];u16 object=0;
    for(u8 yy=top;yy<=bottom;++yy){
        u16 cell=(u16)yy*64+left;u8 n=right-left+1;
        ReadWorldRow((u16)LEVEL_BLOCKED,cell,blocked,n);
        for(u8 i=0;i<n;++i){
            if(blocked[i]){
                /* NES clips corners for terrain and blocking objects,
                 * including breakable/secret walls. Use the unwrapped
                 * column for the 511/0 seam. */
                s8 dx=((left+i)&~1)*8-x,dy=(yy&~1)*8-y;
                if(dx<0)dx=-dx;if(dy<0)dy=-dy;
                if((u8)(dx+dy)>=24)continue;
                u8 o;Read(LEVEL_INTERACTION+(cell&~63)+((cell+i)&63),&o,1);
                /* NES $8758/$87f7 scans actors before terrain; equal
                 * clearance retains the actor. Finish this footprint so
                 * a preceding wall cannot hide a melee target. */
                if(!o){if(!object)object=1;continue;}
                u8 kind;Read(LEVEL_OBJECT_KIND+o-1,&kind,1);
                /* NES $8b47/$bbdc: low object kinds except3 do not request
                 * melee. Their zero clearance takes the terrain slide path. */
                if(!Walkover(kind))object=kind<0x12&&kind!=3?1:512|o;
            }
        }
    }
    return object;
}
