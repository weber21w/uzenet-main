#ifndef KITTY_BOT_H
#define KITTY_BOT_H
/* Deterministic, integer-only teammates. Three pad bits per cat fit in two
 * bytes. Exactly one cat may think per simulation tick; video never runs AI. */
static uint16_t botInputs;
static uint8_t botHumanMask;
/* Two bits per cat identify its console; botInputs bits 12..15 mark port 2. */
static uint8_t catOwners;

static int16_t botDistance(int16_t x,int16_t other) {
    return deltaX(other*16,x*16)/16;
}
static uint8_t botThink(uint8_t seat) {
    const Cat *c=&cats[seat];
    if(!c->lives || c->death) return 0;
    int16_t x=c->body.x/16+4,y=c->body.y/16;
    int16_t tx=((ticks/256+seat)&1)?224:32,ty=136;
    uint16_t best=65535;
    uint8_t dangerous=0;
    if(bonus) {
        for(uint8_t i=0;i<10;i++) if(bonusMask&(1<<i)) {
            int16_t cx=pgm_read_byte(&bonusX[i]),cy=pgm_read_byte(&bonusY[i])-8;
            uint16_t cost=abs(botDistance(x,cx))+2*abs(cy-y);
            if(cost<best) { best=cost; tx=cx; ty=cy; }
        }
    } else {
        for(uint8_t i=0;i<ENEMIES;i++) {
            const Enemy *e=&enemies[i];
            if(e->active!=ACTOR_WALK) continue;
            int16_t ex=e->body.x/16+4,ey=e->body.y/16;
            uint8_t danger=e->kind<TOKEN && !e->stun;
            uint16_t cost=abs(botDistance(x,ex))+2*abs(ey-y);
            if(!danger) cost/=2;
            else cost+=64;
            /* Deterministic tie-breaking spreads teammates over equal targets. */
            cost+=(i+seat)&3;
            if(cost<best) { best=cost; tx=ex; ty=ey; dangerous=danger; }
        }
    }
    int16_t dx=botDistance(x,tx),dy=ty-y;
    uint8_t jump=0;
    if(dy<-20) {
        if(dangerous && abs(dx)<18 && dy>=-72) jump=1; /* Bump from below. */
        else {
            /* Climb beside a ledge, rather than repeatedly jumping into its
             * underside. Once above it, normal target steering lands on it. */
            uint8_t chosen=255,nearest=255;
            for(uint8_t i=0;i<PLATFORMS;i++) {
                uint8_t top=pgm_read_byte(&platforms[i].top);
                int16_t rise=y+16-top;
                if(rise>0 && rise<=64 && top>=ty+16 && rise<nearest) { chosen=i; nearest=rise; }
            }
            if(chosen!=255) {
                Platform p=platform(chosen);
                int16_t left=(p.left+248)%256,right=(p.right+8)%256;
                int16_t dl=botDistance(x,left),dr=botDistance(x,right);
                int16_t edge=abs(dl)<abs(dr)?left:right;
                if(y>p.top-16) {
                    dx=botDistance(x,edge);
                    if(abs(dx)<6) { dx=0; jump=1; }
                }
            } else if(c->body.grounded) jump=1;
        }
    } else if(dy>20 && c->body.grounded) {
        for(uint8_t i=0;i<PLATFORMS;i++) {
            Platform p=platform(i);
            if(y+16!=p.top || x<(int16_t)p.left || x>=(int16_t)p.right) continue;
            int16_t dl=botDistance(x,(p.left+248)%256),dr=botDistance(x,(p.right+8)%256);
            dx=abs(dl)<abs(dr)?dl:dr; break;
        }
    } else if(dangerous && abs(dx)<28 && abs(dy)<18) {
        jump=1;
        if(abs(dx)<12 && !c->invulnerable) dx=-dx;
    }
    for(uint8_t i=0;i<2;i++) if(hazards[i].active &&
        abs(hazards[i].y/16-y)<24) {
        int16_t danger=botDistance(x,hazards[i].x/16);
        if(abs(danger)<28) { dx=danger>=0?-32:32; jump=1; }
    }
    uint8_t pad=dx<-3?KN_LEFT:(dx>3?KN_RIGHT:0);
    if(jump && c->body.grounded) pad|=KN_JUMP;
    if(c->respawn && !pad) pad=seat&1?KN_RIGHT:KN_LEFT;
    return pad;
}
static uint8_t botPad(uint8_t seat) {
    uint8_t shift=seat*3;
    if((ticks&3)==seat) {
        uint16_t mask=(uint16_t)7<<shift;
        botInputs=(botInputs&~mask)|((uint16_t)botThink(seat)<<shift);
    }
    return (botInputs>>shift)&7;
}
#endif
