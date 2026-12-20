#include "Zombienator.h"
#include "znetwork.h"
#include <spiram.h>

#define REMOTE_COUNT (8*(znet.players-1))
#define SHOT_BASE 512
typedef struct {uint16_t x,y;uint8_t aim,ttl;} RemoteShot;
static uint32_t pack(uint8_t kind,uint16_t x,uint16_t y,uint8_t flags){
    return (uint32_t)(x&1023)|((uint32_t)(y>>1)<<10)|((uint32_t)kind<<20)|((uint32_t)flags<<24);
}
uint8_t ZPeerIndex(uint8_t seat){return seat<znet.seat?seat:seat-1;}
uint8_t ZPlayerPosition(uint8_t seat,int *x,int *y){
    if(!(znet.active&(1<<seat)))return 0;
    if(seat==znet.seat){*x=world.local.x;*y=world.local.y;return world.local.life>0;}
    RemotePlayer *p=&world.authority.peers[ZPeerIndex(seat)];
    *x=p->tx;*y=p->ty;return (p->flags&3)!=0;
}
void ZRemoteRead(uint8_t i,RemoteZombie *z){SpiRamReadInto(0,(uint16_t)i*sizeof *z,z,sizeof *z);}
void ZRemoteWrite(uint8_t i,const RemoteZombie *z){SpiRamWriteFrom(0,(uint16_t)i*sizeof *z,(void*)z,sizeof *z);}
static uint8_t state(const ZombieStruct *z){
    if(z->kill==3)return 0;
    if(z->kill<0)return 1;
    if(z->kill==0)return 2+(z->sprite.body&3);
    return z->kill<3?6:7;
}
static uint32_t zombie_packet(uint8_t i){
    ZombieStruct *z=&world.zombies[i];
    return pack(i,z->x,z->y,world.authority.generation[i]|(state(z)<<5));
}
void ZAuthorityBegin(void){
    memset(&world.authority,0,sizeof world.authority);
    RemoteZombie z;memset(&z,0,sizeof z);
    for(uint8_t i=0;i<24;i++)ZRemoteWrite(i,&z);
    RemoteShot shot={0};
    for(uint8_t i=0;i<3;i++)SpiRamWriteFrom(0,SHOT_BASE+i*sizeof shot,&shot,sizeof shot);
    world.authority.dirty=255;ZRespawnLocal();
}
void ZAuthorityRoster(uint8_t active,uint8_t host,uint16_t epoch){
    if(epoch!=znet.epoch){
        memset(world.authority.peers,0,sizeof world.authority.peers);
        RemoteZombie z={0};for(uint8_t i=0;i<24;i++)ZRemoteWrite(i,&z);
        world.authority.hits=0;world.authority.dirty=255;
    }
    if((!znet.epoch||host!=znet.host)&&znet.seat!=host)
        memset(world.authority.pickup_generation,255,sizeof world.authority.pickup_generation);
    znet.active=active;znet.host=host;znet.epoch=epoch;
}
void ZAuthoritySpawn(uint8_t i){
    world.authority.generation[i]=(world.authority.generation[i]+1)&31;
    /* A slot must publish its previous retirement before reuse. The transport
     * admits only two unconsumed samples, and cooldown also limits churn. */
    world.authority.cooldown[i]=60;world.authority.dirty|=1<<i;
}
/* Four fractional bits prevent slow actors pausing until the final lerp ticks. */
static uint8_t smooth(uint16_t *x,uint16_t target,uint8_t left,uint8_t fraction){
    uint16_t fixed=(*x<<4)|fraction;
    uint16_t destination=target<<4;
    /* Bursty delivery (or an eight-bit timestamp wrapping during a stall)
     * must not turn a large correction into a two-frame teleport. */
    uint16_t distance=destination>fixed?destination-fixed:fixed-destination;
    uint16_t step=distance/left;if(step>32)step=32;
    if(destination>fixed)fixed+=step;
    else fixed-=step;
    *x=fixed>>4;return fixed&15;
}
static uint8_t interval(uint8_t stamp){
    uint8_t ticks=world.game.frames-stamp;
    return ticks<2?2:ticks>120?120:ticks;
}
void ZAuthorityTick(void){
    for(uint8_t i=0;i<8;i++)if(world.authority.cooldown[i])world.authority.cooldown[i]--;
    for(uint8_t i=0;i<znet.players-1;i++){
        RemotePlayer *p=&world.authority.peers[i];
        if(p->left){p->fraction=smooth(&p->x,p->tx,p->left,p->fraction&15)|(smooth(&p->y,p->ty,p->left,p->fraction>>4)<<4);if(p->left>1)p->left--;else p->left=p->x!=p->tx||p->y!=p->ty||p->fraction;}
        RemoteShot s;SpiRamReadInto(0,SHOT_BASE+i*sizeof s,&s,sizeof s);
        if(s.ttl){
            /* Cosmetic remote tracer. Damage is resolved by each shooter. */
            uint8_t a=s.aim&63;s.x+=(a<16||a>48)?3:(a>16&&a<48)?-3:0;
            s.y+=(a>0&&a<32)?4:(a>32)?-4:0;s.ttl--;
            SpiRamWriteFrom(0,SHOT_BASE+i*sizeof s,&s,sizeof s);
        }
    }
    for(uint8_t i=0;i<REMOTE_COUNT;i++){
        RemoteZombie z;ZRemoteRead(i,&z);
        if(z.left){z.fraction=smooth(&z.x,z.tx,z.left,z.fraction&15)|(smooth(&z.y,z.ty,z.left,z.fraction>>4)<<4);if(z.left>1)z.left--;else z.left=z.x!=z.tx||z.y!=z.ty||z.fraction;ZRemoteWrite(i,&z);}
        if(z.state>=1&&z.state<=5&&world.local.life>0&&!(world.local.flags&PLAYERHURT)&&
           abs((int)z.x-world.local.x)<6&&abs((int)z.y-world.local.y)<7){
            world.local.life--;world.local.flags|=PLAYERHURT;world.local.hurtcount=0;
            ZEffect(world.local.life?23:24,0x90,false);
        }
    }
}
static uint32_t pickup_packet(uint8_t i){
    PowerStruct *p=&world.game.powerups[i];
    return pack(p->type?12:13,p->megax*8+p->x,(p->megay*4+p->y)*2,
        i|(world.authority.pickup_generation[i]<<4));
}
void ZAuthorityPickupSpawn(uint8_t i){
    world.authority.pickup_generation[i]=(world.authority.pickup_generation[i]+1)&15;
    world.authority.pickup=pickup_packet(i);
}
uint8_t ZAuthorityKey(uint32_t packet){
    uint8_t kind=(packet>>20)&15;
    /* Share the four remaining cache lanes by pickup slot, not by spawn vs
     * removal. A removal supersedes a spawn in the same lane. */
    return kind==12||kind==13?12+((packet>>24)&3):kind;
}
uint32_t ZAuthorityPacket(void){
    AuthorityState *a=&world.authority;a->sent_kind=8;
    /* One player update per four records leaves more bandwidth for the eight
     * independently moving zombies; total UART/network traffic is unchanged. */
    if(!(a->turn++&3)){
        PlayerStruct *p=&world.local;
        return pack(8,p->x,p->y,(p->life>0?p->life:0)|((p->sprite.body&3)<<2)|
            (p->gunnr<<4)|((p->joypad&0xf0)?64:0)|((p->flags&PLAYERHURT)?128:0));
    }
    if(a->hits&&(a->turn&7)==2){
        for(uint8_t n=0;n<REMOTE_COUNT;n++){
            uint8_t i=a->hit_scan++;if(a->hit_scan>=REMOTE_COUNT)a->hit_scan=0;
            if(a->hits&((uint32_t)1<<i)){
                RemoteZombie z;ZRemoteRead(i,&z);uint8_t owner=i/8;if(owner>=znet.seat)owner++;
                a->sent_kind=9;a->sent_index=i;
                return ((uint32_t)9<<20)|owner|((uint32_t)(i&7)<<2)|((uint32_t)z.generation<<5);
            }
        }
    }
    /* Reserve bandwidth for pickups/shots even while zombie slots are dirty. */
    if((a->turn&7)==4){
        if(a->pickup){a->sent_kind=11;return a->pickup;}
        if(znet.seat==znet.host){
            uint8_t i=a->pickup_cursor++;if(a->pickup_cursor==MAX_POWERUPS)a->pickup_cursor=0;
            a->sent_kind=12;return pickup_packet(i);
        }
        if(a->shot){a->sent_kind=10;return a->shot;}
    }
    if(a->dirty){
        uint8_t i=a->cursor;while(!(a->dirty&(1<<i)))i=(i+1)&7;
        a->cursor=(i+1)&7;
        a->sent_kind=0;a->sent_index=i;return zombie_packet(i);
    }
    if((a->turn&15)==8&&a->shot){a->sent_kind=10;return a->shot;}
    uint8_t i=a->cursor;a->cursor=(i+1)&7;a->sent_kind=0;a->sent_index=i;
    return zombie_packet(i);
}
void ZAuthoritySent(void){
    AuthorityState *a=&world.authority;
    if(a->sent_kind==0&&!((zombie_packet(a->sent_index)^znet.sending)&0xff000000UL))a->dirty&=~(1<<a->sent_index);
    else if(a->sent_kind==10&&a->shot==znet.sending)a->shot=0;
    else if(a->sent_kind==11&&a->pickup==znet.sending&&znet.seat==znet.host)a->pickup=0;
}
uint8_t ZAuthorityReceive(uint8_t seat,uint32_t packet){
    if(seat>=znet.players||seat==znet.seat||!(znet.active&(1<<seat)))return 0;
    uint8_t kind=(packet>>20)&15,flags=packet>>24,peer=ZPeerIndex(seat);
    uint16_t x=packet&1023,y=((packet>>10)&1023)*2;
    if(kind<9||kind==10){if(x>780||y>1088)return 0;}
    if(kind<8){
        uint8_t i=peer*8+kind;RemoteZombie z;ZRemoteRead(i,&z);
        uint8_t generation=flags&31,s=flags>>5;
        if(z.generation!=generation){
            world.authority.hits&=~((uint32_t)1<<i);z.state=0;z.x=x;z.y=y;z.fraction=0;
        }
        if(s==0||s>=6)world.authority.hits&=~((uint32_t)1<<i);
        if(!(z.state&128))z.state=s;
        z.generation=generation;z.tx=x;z.ty=y;z.left=interval(z.stamp);z.stamp=world.game.frames;ZRemoteWrite(i,&z);
    }else if(kind==8){
        RemotePlayer *p=&world.authority.peers[peer];
        if(!(p->flags&3)){p->x=x;p->y=y;p->fraction=0;}
        p->tx=x;p->ty=y;p->flags=flags;p->left=interval(p->stamp);p->stamp=world.game.frames;
    }else if(kind==9){
        uint8_t owner=packet&3,i=(packet>>2)&7,generation=(packet>>5)&31;
        if(owner==znet.seat&&generation==world.authority.generation[i]&&world.zombies[i].kill<=0){
            world.zombies[i].kill=1;world.authority.dirty|=1<<i;
        }
    }else if(kind==10){
        RemoteShot s={x,y,flags,12};SpiRamWriteFrom(0,SHOT_BASE+peer*sizeof s,&s,sizeof s);
    }else if(kind==11){
        for(uint8_t i=0;i<MAX_POWERUPS;i++){
            PowerStruct *p=&world.game.powerups[i];
            if(p->type&&p->megax*8+p->x==x&&p->megay*4+p->y==y/2){
                p->type=0;if(znet.seat==znet.host)world.authority.pickup=pickup_packet(i);
            }
        }
    }else if(kind==12||kind==13){
        uint8_t i=flags&15,generation=flags>>4;
        if(seat!=znet.host||i>=MAX_POWERUPS||x>=128||y>=256)return 0;
        PowerStruct *p=&world.game.powerups[i];
        /* Same-generation refreshes cannot resurrect a locally collected can. */
        if(world.authority.pickup_generation[i]!=generation){
            if(world.authority.pickup==pack(11,p->megax*8+p->x,(p->megay*4+p->y)*2,0))world.authority.pickup=0;
            world.authority.pickup_generation[i]=generation;
            p->megax=x/8;p->x=x&7;p->megay=y/8;p->y=(y/2)&3;
            p->tile=66;p->size=20;p->type=kind==12;
        }else if(kind==13)p->type=0;
        if(kind==13&&world.authority.pickup==pack(11,x,y,0))world.authority.pickup=0;
    }else return 0;
    return 1;
}
uint8_t ZRemoteHits(ItemStruct *shot,uint8_t limit){
    uint8_t hits=0;
    for(uint8_t i=0;i<REMOTE_COUNT&&hits<limit;i++){
        RemoteZombie z;ZRemoteRead(i,&z);
        if(z.state<1||z.state>5)continue;
        if(abs(shot->x-z.x)<TILE_WIDTH&&abs(shot->y-z.y)<TILE_HEIGHT){
            z.state|=128;ZRemoteWrite(i,&z);world.authority.hits|=(uint32_t)1<<i;hits++;
        }
    }
    return hits;
}
void ZAuthorityShot(PlayerStruct *p){
    static const uint8_t angles[4] PROGMEM={16,48,32,0};
    uint8_t aim=p->aim&128?p->aim&63:pgm_read_byte(angles+(p->sprite.body&3));
    world.authority.shot=pack(10,p->x,p->y,aim|(p->gunnr<<6));
}
void ZAuthorityPickup(PowerStruct *p){
    p->type=0;
    world.authority.pickup=znet.seat!=znet.host?pack(11,p->megax*8+p->x,(p->megay*4+p->y)*2,0):pickup_packet(p-world.game.powerups);
}

/* Presentation helpers live beside the physical sprite allocator. */
void ZRemoteShotRead(uint8_t i,uint16_t *x,uint16_t *y,uint8_t *tile){
    RemoteShot s;SpiRamReadInto(0,SHOT_BASE+i*sizeof s,&s,sizeof s);
    *x=s.x;*y=s.y;*tile=s.ttl?64+((s.aim>>6)&1):0;
}
