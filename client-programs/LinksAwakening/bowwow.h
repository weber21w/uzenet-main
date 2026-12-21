/* Post-rescue companion. Its seven poses and palettes are ROM-derived. */
static void BowFrame(void){
    Actor *b=&bow_actor,*a=actors,*target=a;
    b->hp=opening_room && !interior && !exploration && (SpiRamReadU8(1,BOWWOW_FLAGS+selection)&2);
    if(!b->hp)return;
    if(bow_room!=world_room){
        bow_room=world_room;b->x=a->x;b->y=a->y;b->frame=b->stun=0;
        bow_ink=pgm_read_byte(bow_inks+world_room);
    }
    if(b->frame){--b->frame;return;}
    for(u8 i=0;i<entity_count;++i){Actor *e=actors+i+1;
        if(e->hp && (e->stun==124 || e->stun==126) && Near(a->x,a->y,e->x,e->y,48)){
            target=e;
            if(Near(b->x,b->y,e->x,e->y,e->stun==124?22:14)){
                b->stun=i+1;b->frame=24;Sfx(SFX_BARK);return;
            }
            break;
        }
    }
    if(target==a && Near(a->x,a->y,b->x,b->y,24))return;
    s16 dx=(s16)target->x-b->x,dy=(s16)target->y-b->y;
    if(abs(dx)>abs(dy)){b->dir=dx<0?2:3;b->x+=dx<0?(dx<-1?-2:-1):dx>1?2:1;}
    else if(dy){b->dir=dy<0?1:0;b->y+=dy<0?(dy<-1?-2:-1):dy>1?2:1;}
}
static void BowPaint(void){
    Actor *b=&bow_actor;
    if(!opening_room || interior || exploration || bow_room!=world_room || !b->hp || !b->stun || b->frame>16 || b->frame<13)return;
    Actor *e=actors+b->stun;
    if(e->stun==124){
        u8 row=16-b->frame;
        e->hp=0;
        PatchGrid((u16)(e->y/8-1+row)*20+e->x/8-1,ROOM_GIANT+3*528+(u16)row*132,4,1);
    }else if(b->frame==16){
        e->hp=0;PatchObject((e->y>>4)*10+(e->x>>4),ROOM_FLOWER+(u16)(b->stun-1)*396+2*132);
    }
}
