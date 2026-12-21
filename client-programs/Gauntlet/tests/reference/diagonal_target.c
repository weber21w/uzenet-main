/* Original ordered diagonal component probes and tie rules. */
static u16 DiagonalTargetReference(s8 dx,s8 dy){
    u8 cx=16,cy=16,tx=128,ty=128;
    u8 col=((player_px>>1)+(dx<0?-8:0))>>3;
    /* Three actor columns, then the same three terrain columns.
     * Bit 2 selects the second pass; the low bits select the column. */
    for(u8 n=0;n<7;++n){
        if(n==3)continue;
        u8 column=(col+(n&3))&31;
        u8 slot=n&4?128:NesRead(0x100+column),terrain=n&4?5:0;
        while(slot<128||terrain){
            u8 target=slot,ox,oy;
            if(slot<128){
                u8 kind=NesRead(0x400+slot);
                ox=MovingX(slot,kind);oy=NesRead(0x500+slot);
                slot=NesRead(0x380+slot);
                if(target<2||!kind||kind==18||Walkover(kind))continue;
            }else{
                /* NES $87c3-$880f: terrain contributes to each component
                 * after actors. Equal clearance keeps the earlier actor;
                 * the Y component still wins the final X/Y tie. */
                ox=column*8;oy=((player_py>>4)+--terrain-2)*8;
                if(!TerrainAt(ox>>2,oy>>2))continue;
                target=128;
            }
            {
                s16 ax=((ox*2-player_px+256)&511)-256;
                s16 ay=(s16)oy*2-player_py;
                if(dx<0)ax=-ax;if(dy<0)ay=-ay;
                u8 c=DiagonalClearance(ax,ay);
                if(c<cx){cx=c;tx=target;}
                c=DiagonalClearance(ay,ax);
                if(c<cy){cy=c;ty=target;}
            }
        }
    }
    u8 slot=cx<cy?tx:ty;
    if(slot<128){
        u8 kind=NesRead(0x400+slot);
        return (kind<18&&kind!=3)||kind==24||kind==25?1:(kind==47?512:256)|(slot+1);
    }
    return 1;
}
