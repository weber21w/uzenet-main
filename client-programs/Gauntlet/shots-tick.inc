/* Retained C reference for the two-player projectile update. */
static u8 __attribute__((noinline)) ShotsTick(void){
    u8 work=0;
    for(u8 i=0;i<2;++i){
        Shot *s=shots+i;if(!s->life)continue;
        u8 hero=player_count==2&&i?other.character:player_class;
        u8 upgrades=player_count==2&&i?other.upgrades:player_upgrades;
        u8 flags=player_count==2&&i?other.effects[0]:player_effects[0];
        u8 amount=pgm_read_byte(hero_shot+hero)+((upgrades>>1)&1);
        /* NES shots occupy their slot until impact or viewport exit. The
         * co-op world-range policy remains independent of either camera. */
        if(player_count!=1&&!--s->life)continue;
        do{
            s16 x=s->x+2*(s8)pgm_read_byte(dx+s->direction);
            s16 y=s->y+2*(s8)pgm_read_byte(dy+s->direction);
            if(x<0||x>508||y<0||y>476){s->life=0;break;}
            if(!ProjectileInView((x+2)>>1,(y+2)>>1)){s->life=0;break;}
            /* NES $b115-$b125: only warrior shots test collisions when
             * both center coordinates are multiples of eight half-pixels. */
            if(hero&&!(((x+2)|(y+2))&15))goto advance_shot;
            u8 owner=0,wall=0,object=0;
            {
                /* Resolve an exact grid corner toward travel on each axis. */
                u16 cx=x+2-(s->direction>=5),cy=y+2-(s->direction>=3&&s->direction<=5);
                u16 cell=(cy>>3)*64+(cx>>3);u8 b,o;
                Read(LEVEL_BLOCKED+cell,&b,1);
                wall|=b;
                if(b){Read(LEVEL_INTERACTION+cell,&o,1);if(o){
                    object=o;Read(LEVEL_OBJECT_KIND+o-1,&b,1);
                    if(b==1)wall=0; /* Stun tiles do not intercept arrows. */
                }}
            }
            if(wall&&!object){
                if(flags&4){s->x=x;s->y=y;Ricochet(s,i,((x+2)>>4)*8,((y+2)>>4)*8);}
                else s->life=0;
                break;
            }
            owner=object?object:ContactAt((x+2)>>1,(y+2)>>1,0);
            if(owner){
                if(work||interaction_work||(wall&&reveal_pending))break;
                u8 action=ProjectileImpact(owner,amount,flags,i);
                if(!action)goto advance_shot;
                if(action==1)s->life=0;
                else {
                    s->x=x;s->y=y;
                    if(action==3)Ricochet(s,i,ObjectX(owner-1),NesRead(0x500+owner-1));
                }
                GAME_METRIC(++shot_hits);work=1;
                break;
            }
advance_shot:
            s->x=x;s->y=y;
        }while(0);
    }
    return work;
}
