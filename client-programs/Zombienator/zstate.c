#include "Zombienator.h"
#include "data/collision.inc"
ZState world;
uint8_t z_replay,z_online,z_redraw;
void ZSeed(uint32_t seed){world.random=seed?seed:1;}
uint16_t ZRandom(void){
    uint32_t x=world.random;x^=x<<13;x^=x>>17;x^=x<<5;
    world.random=x;return (uint16_t)(x>>16)&0x7fff;
}
void ZEffect(uint8_t patch,uint8_t volume,bool retrigger){
    if(!z_replay)TriggerFx(patch,volume,retrigger);
}
uint8_t ZMapTile(MainStruct *m,int x,int y){
    if(x<0||x>=32||y<0||y>=32+m->players)return 15;
    if(y<m->players)return 13;
    return ZWorldTile(x+m->x.p*8,y+m->y.p*4,m->players);
}
uint8_t ZWorldTile(int x,int y,uint8_t players){
    y-=players;
    if(x<0||y<0||x>=MAP_MEGA_WIDTH*8||y>=MAP_MEGA_HEIGHT*4)return 15;
    uint8_t mx=x>>3,my=y>>2;
    if(mx>=MAP_MEGA_WIDTH||my>=MAP_MEGA_HEIGHT)return 15;
    const MapStruct *p=(const MapStruct*)pgm_read_word(&graveyard_map[mx][my]);
    uint8_t index=p-graveyard_array;
    uint8_t tile=pgm_read_byte(&collision_tiles[index][(y&3)*8+(x&7)]);
    return tile<4 ? tile ^ ((players&1)<<1) : tile;
}
static void draw_chunk(MainStruct *m,uint8_t x,uint8_t y){
    const MapStruct *p=(const MapStruct*)pgm_read_word(&graveyard_map[m->x.p+x][m->y.p+y]);
    const uint8_t *src=collision_tiles[p-graveyard_array];
    uint8_t *dst=(uint8_t*)vram+(uint16_t)(y*4+m->players)*32+x*8;
    uint8_t parity=(m->players&1)<<1;
    for(uint8_t row=0;row<4;row++){
        for(uint8_t col=0;col<8;col++){
            uint8_t tile=pgm_read_byte(src++);
            *dst++=tile<4?tile^parity:tile;
        }
        dst+=24;
    }
}
void ZDrawMapCache(MainStruct *m){
    uint8_t *base=(uint8_t*)vram+(uint16_t)m->players*32;
    if(m->x.scrolled==127||m->y.scrolled==127){
        for(uint8_t y=0;y<8;y++)for(uint8_t x=0;x<4;x++)draw_chunk(m,x,y);
    }else if(m->y.scrolled){
        if(m->y.scrolled<0)memmove(base+128,base,896);
        else memmove(base,base+128,896);
        for(uint8_t x=0;x<4;x++)draw_chunk(m,x,m->y.scrolled<0?0:7);
    }else if(m->x.scrolled){
        if(m->x.scrolled<0)memmove(base+8,base,1016);
        else memmove(base,base+8,1016);
        for(uint8_t y=0;y<8;y++)draw_chunk(m,m->x.scrolled<0?0:3,y);
    }
}
void ZUpdatePickups(MainStruct *m,GameStruct *g){
    for(uint8_t i=0;i<MAX_POWERUPS;i++){
        PowerStruct *p=&g->powerups[i];if(!p->type)continue;
        int x=((int)p->megax-m->x.p)*8+p->x;
        int y=((int)p->megay-m->y.p)*4+p->y;
        if((z_online ? ZWorldTile(p->megax*8+p->x,p->megay*4+p->y+m->players,m->players)>3 :
            x>=0&&x<32&&y>=0&&y<32&&ZMapTile(m,x,y+m->players)>3)){
            memset(p,0,sizeof *p);
        }
    }
}
uint32_t ZHash(void){
    uint32_t h=2166136261UL;const uint8_t *p=(const uint8_t*)&world;
    for(uint16_t i=0;i<sizeof world;i++){h^=p[i];h*=16777619UL;}
    return h;
}
