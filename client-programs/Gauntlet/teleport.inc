/* NES $a003: exits are 16 pixels from a portal, tested at 8-pixel anchors.
 * This deliberately differs from the walking collision footprint. */
static u8 PortalExits(u8 slot){
    u8 x=ObjectX(slot),y=NesRead(0x500+slot),mask=0;
    for(u8 d=0;d<8;++d){
        u8 xx=(x+8*(s8)pgm_read_byte(dx+d))&252;
        u8 yy=(y+8*(s8)pgm_read_byte(dy+d))&252;
        u8 blocked=TerrainAt(xx>>2,yy>>2);
        if(!blocked)for(u8 o=NesRead(0x100+((xx+4U)>>3));o<128;o=NesRead(0x380+o)){
            if((NesRead(0x500+o)&252)!=yy)continue;
            u8 kind=NesRead(0x400+o);
            if(kind==13||kind==14||kind==47)blocked=!player_keys;
            else if(kind==53||kind==51||kind==52)blocked=player_keys+player_bombs>=16;
            else blocked=kind==2||(kind>=4&&kind<=9)||kind==76||kind==77;
            break;
        }
        if(!blocked)mask|=GameBit(d);
    }
    return mask;
}
/* NES $8520/$b097: nearest usable portal in the active camera, with the
 * original byte distance, sign classification and frame-parity tie break. */
static u8 __attribute__((noinline)) PortalTarget(u8 source){
    u8 selected=source,best=255,last=128;
    NesWrite(0x75,source);
    u8 sx=ObjectX(source),sy=NesRead(0x500+source);
    for(u8 slot=NesRead(0x69);slot<128;slot=SpiRamReadU8(1,(u16)LEVEL_NES_RAM+0x580+slot)){
        NesWrite(0x73,slot);
        u8 x=ObjectX(slot),y=NesRead(0x500+slot);
        u8 rx=x-NesRead(0x5f),ry=y-NesRead(0x61);
        if(y<NesRead(0x61))ry+=240;
        if(rx<8||rx>=117||ry<10||ry>=106||slot==source||!PortalExits(slot))continue;
        u8 ax=sx>=x?sx-x:x-sx,ay=sy>=y?sy-y:y-sy;
        u8 distance=ax+ay,sign=distance;
        u8 nx=(u8)(sx-x)&128,ny=(u8)(sy-y)&128;
        if((!ny&&(nx||distance>=ax))||(ny&&nx&&distance<ax))sign=128;
        if(distance>best)continue;
        if(distance==best){
            if(!((sign^last)&128)){if(game_frame&1)continue;}
            else if(sign&128)continue;
        }
        selected=slot;best=distance;last=sign;
    }
    NesWrite(0x87,best);return selected;
}
static u8 __attribute__((noinline)) TeleportTick(u16 buttons,u8 who){
    if(!player_teleport){
        if(player_attack&128)return 0;
        u8 object=ContactAt((player_px>>1)+4,(player_py>>1)+4,0);
        if(!object||NesRead(0x400+object-1)!=62)return 0;
        player_teleport=PortalTarget(object-1)+1;player_attack=60;GameSound(SFX_TELEPORT);
    }
    player_firing=0;
    if(player_attack){
        u8 step=player_teleport==255?1:2;
        player_attack=player_attack>step?player_attack-step:0;
    }else if(player_teleport!=255){
        u8 slot=player_teleport-1,mask=PortalExits(slot);
        s8 x=!!(buttons&BTN_RIGHT)-!!(buttons&BTN_LEFT),y=!!(buttons&BTN_DOWN)-!!(buttons&BTN_UP);
        u8 preferred=(x||y)?(Facing(x,y)):game_frame;
        static const s8 order[8] PROGMEM={0,1,-1,2,-2,3,-3,4};
        u8 direction=0;
        for(u8 i=0;i<8;++i){direction=(preferred+(s8)pgm_read_byte(order+i))&7;if(mask&(GameBit(direction)))break;}
        player_px=(u16)(u8)(ObjectX(slot)+8*(s8)pgm_read_byte(dx+direction))*2;
        player_py=(u16)(u8)(NesRead(0x500+slot)+8*(s8)pgm_read_byte(dy+direction))*2;
        player_x=player_px>>3;player_y=player_py>>3;PlayerRelink(who);
        player_teleport=255;player_attack=59;
    }else player_teleport=0;
    return 1;
}
