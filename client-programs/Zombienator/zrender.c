/* Presentation owns VRAM, physical sprites and the local mouse cursor. */
#include "Zombienator.h"
#include "zinput.h"
#include "znetwork.h"
uint16_t z_camera_x,z_camera_y;
static uint8_t rendered_x=255,rendered_y=255;
static uint16_t rendered_pickups[MAX_POWERUPS];
static struct {uint16_t score;uint8_t ammo,icon;int8_t life;uint8_t message;} hud_cache;
static uint8_t hud_valid;
static uint8_t zombie_draw_start;

void ZViewForPlayer(MainStruct *view,uint8_t player){
    *view=world.mains;
    int x=(int)world.players[player].x-66,y=(int)world.players[player].y-108;
    if(x<0)x=0;if(y<0)y=0;
    if(x>MAP_MEGA_WIDTH*48-SCREEN_WIDTH)x=MAP_MEGA_WIDTH*48-SCREEN_WIDTH;
    if(y>MAP_MEGA_HEIGHT*32-192)y=MAP_MEGA_HEIGHT*32-192;
    view->x.p=x/48;if(view->x.p>MAP_MEGA_WIDTH-4)view->x.p=MAP_MEGA_WIDTH-4;
    view->y.p=y/32;if(view->y.p>MAP_MEGA_HEIGHT-8)view->y.p=MAP_MEGA_HEIGHT-8;
    view->x.s=x-view->x.p*48;view->y.s=y-view->y.p*32;
}

static uint8_t visible(int x,int y){
    x-=z_camera_x;y-=z_camera_y+(world.mains.players==2?TILE_HEIGHT:0);
    return x>=0&&x<SCREEN_WIDTH+TILE_WIDTH&&y>=0&&y<Z_DISPLAY_HEIGHT+TILE_HEIGHT;
}
static void project(uint8_t slot,int x,int y){
    /* Clip signed coordinates before narrowing: offscreen actors never wrap. */
    if(!visible(x,y)){
        sprites[slot].x=Z_HIDDEN_SPRITE;return;
    }
    sprites[slot].x=x-z_camera_x;
    sprites[slot].y=y-z_camera_y-(world.mains.players==2?TILE_HEIGHT:0);
}
static uint8_t free_sprite(uint8_t slot){
    while(slot<31&&sprites[slot].x!=Z_HIDDEN_SPRITE)slot++;
    return slot;
}
static uint8_t draw_actor(int x,int y,uint8_t tile,uint8_t lower,uint8_t slot){
    x-=z_camera_x;y-=z_camera_y+(world.mains.players==2?TILE_HEIGHT:0);
    if((uint16_t)x>=SCREEN_WIDTH+TILE_WIDTH)return slot;
    uint8_t top=(uint16_t)y<Z_DISPLAY_HEIGHT+TILE_HEIGHT;
    uint8_t bottom=lower&&(uint16_t)(y+8)<Z_DISPLAY_HEIGHT+TILE_HEIGHT;
    if(!top&&!bottom)return slot;
    uint8_t a=free_sprite(slot),b=a;
    if(top&&bottom)b=free_sprite(a+1);
    if(a>=31||b>=31)return a;
    if(top){sprites[a].tileIndex=tile;sprites[a].x=x;sprites[a].y=y;}
    if(bottom){sprites[b].tileIndex=lower;sprites[b].x=x;sprites[b].y=y+8;}
    return b+1;
}
static uint8_t present_zombie(ZombieStruct *z,uint8_t slot){
    if(z->kill==3||z->kill>20)return slot;
    return draw_actor(z->x,z->y,world.picture[z->sprite.nrsprite],z->kill>=0?world.picture[z->sprite.nrsprite+1]:0,slot);
}
static uint8_t present_remote(uint8_t index,uint8_t slot){
    RemoteZombie z;ZRemoteRead(index,&z);
    if(!z.state||z.state&128)return slot;
    uint8_t top=45,bottom=0;
    if(z.state>=2&&z.state<=5){
        uint8_t body=z.state-2;top+=body;
        bottom=45+(body==2?5:body==3?8:11)+((world.game.frames/6)%3)-1;
    }else if(z.state==6){top=58;bottom=61;}
    else if(z.state==7){top=65;bottom=65;}
    return draw_actor(z.x,z.y,top,bottom,slot);
}
static void present_picture(void){
    /* Mode 2 renders slot zero for empty scanline entries. Its X must stay
     * in the clipping margin: moving it to 166 makes buffer cleanup overwrite
     * initialized RAM beyond the 144-byte scanline buffer. Hide other sprites
     * at X=0 too: the previous scanline list may still refer to them. */
    memset(&sprites[0],0,sizeof sprites[0]);
    for(uint8_t i=1;i<32;i++)sprites[i].x=Z_HIDDEN_SPRITE;
    for(uint8_t i=0;i<(z_online?1:world.mains.players);i++){
        PlayerStruct *p=&world.players[i];uint8_t n=p->sprite.nrsprite;
        if(p->life>0 && (!(p->flags&PLAYERHURT)||(world.game.frames&2))){
            project(n,p->x,p->y);project(n+1,p->x,p->y+8);
        }
        for(uint8_t j=0;j<(p->gunnr?3:2);j++){
            ItemStruct *s=&p->shots[j];
            if(s->x!=Z_SHOT_UNUSED)project(s->sprite.nrsprite,s->x,s->y);
        }
    }
    if(z_online){
        for(uint8_t seat=0;seat<znet.players;seat++)if(seat!=znet.seat){
            uint8_t peer=ZPeerIndex(seat),n=6+2*peer;
            RemotePlayer *p=&world.authority.peers[peer];
            if((p->flags&3)&&(!(p->flags&128)||(world.game.frames&2))){
                uint8_t base=1+22*(seat&1),body=(p->flags>>2)&3;
                sprites[n].tileIndex=base+body;
                sprites[n+1].tileIndex=base+(body==2?5:body==3?8:11)+((p->flags&64)?((world.game.frames/6)%3)-1:0);
                project(n,p->x,p->y);project(n+1,p->x,p->y+8);
            }
        }
        for(uint8_t peer=0;peer<znet.players-1;peer++){
            uint16_t x,y;uint8_t tile;ZRemoteShotRead(peer,&x,&y,&tile);
            if(tile){uint8_t slot=free_sprite(1);if(slot<31){sprites[slot].tileIndex=tile;project(slot,x,y);}}
        }
    }
    uint8_t total=z_online?8*znet.players:world.game.zombies;
    if(zombie_draw_start>=total)zombie_draw_start=0;
    uint8_t index=zombie_draw_start,slot=1;
    for(uint8_t i=0;i<total;i++){
        slot=z_online&&index>=8?present_remote(index-8,slot):present_zombie(&world.zombies[index],slot);
        if(slot>=31){zombie_draw_start++;break;}
        if(++index>=total)index=0;
    }
    /* Keep actor-to-sprite assignments stable when the visible crowd fits.
     * Rotate only on allocation pressure, so overflow still shares slots. */

}
static void online_hud(void){
    PlayerStruct *p=&world.local;
    uint8_t message=0;
    if(p->life<=0)message=1;
    else if(world.game.flags&GAMEPAUSED)message=2;
    else if((world.game.frames&2)&&p->conskills>=2)message=p->conskills>=8?5:p->conskills>=3?4:3;
    if(hud_valid&&hud_cache.score==p->killz&&hud_cache.ammo==p->guns[p->gunnr].ammo&&
       hud_cache.icon==p->guns[p->gunnr].icon&&hud_cache.life==p->life&&hud_cache.message==message)return;
    hud_cache.score=p->killz;hud_cache.ammo=p->guns[p->gunnr].ammo;
    hud_cache.icon=p->guns[p->gunnr].icon;hud_cache.life=p->life;hud_cache.message=message;hud_valid=1;
    Fill(0,0,22,1,13);
    for(uint8_t i=0;i<3 && i<p->life;i++)SetTile(i,0,14);
    SetTile(11,0,p->guns[p->gunnr].icon);PrintByte(14,0,p->guns[p->gunnr].ammo,true);
    SetTile(16,0,65);PrintInt(21,0,p->killz,true);
    if(message==1)Print(3,0,PSTR("START!"));
    else if(message==2)Print(3,0,PSTR("PAUSED"));
    else if(message){
        if(message==5)Print(3,0,PSTR("INSANE!"));
        else if(message==4)Print(3,0,PSTR("MULTI!"));
        else Print(3,0,PSTR("DOUBLE!"));
    }
}

static uint16_t pickup_position(MainStruct *m,PowerStruct *p){
    if(!p->type)return 0xffff;
    int x=((int)p->megax-m->x.p)*8+p->x;
    int y=((int)p->megay-m->y.p)*4+p->y;
    return x>=0&&x<32&&y>=0&&y<32 ? (y+m->players)*32+x : 0xffff;
}

static void present_map(MainStruct *m){
    int dx=(int)m->x.p-rendered_x,dy=(int)m->y.p-rendered_y;
    MainStruct view=*m;
    /* Restore old pickup cells before moving the cached map. No simulation
     * state or VRAM is touched during rollback replay. */
    view.x.p=rendered_x;view.y.p=rendered_y;
    for(uint8_t i=0;i<MAX_POWERUPS;i++){
        uint16_t at=rendered_pickups[i],next=pickup_position(m,&world.game.powerups[i]);
        if(!z_redraw && at!=0xffff && (dx||dy||at!=next))
            vram[at]=ZMapTile(&view,at&31,at>>5);
        rendered_pickups[i]=next;
    }
    view.x.p=m->x.p;view.y.p=m->y.p;
    if(z_redraw || dx>1 || dx< -1 || dy>1 || dy< -1){
        view.x.scrolled=view.y.scrolled=127;ZDrawMapCache(&view);
    }else{
        /* Shift each axis separately so diagonal crossings use the correct
         * intermediate map origin for their newly exposed strip. */
        if(dy){
            view.x.p=rendered_x;view.x.scrolled=0;view.y.scrolled=dy;
            ZDrawMapCache(&view);
        }
        if(dx){
            view.x.p=m->x.p;view.x.scrolled=dx;view.y.scrolled=0;
            ZDrawMapCache(&view);
        }
    }
    rendered_x=m->x.p;rendered_y=m->y.p;z_redraw=0;
    for(uint8_t i=0;i<MAX_POWERUPS;i++){
        uint16_t at=rendered_pickups[i];
        if(at!=0xffff)vram[at]=world.game.powerups[i].tile;
    }
}

void ZHideSprites(void){memset(sprites,0,32*sizeof *sprites);hud_valid=0;}
void ZTextScreen(void){
    WaitVsync(1);
    ZHideSprites();
    SetFontTilesIndex(116);
    for(uint8_t i=0;i<2;i++){
        screenSections[i].tileTableAdress=tiles;
        screenSections[i].vramBaseAdress=vram;
        screenSections[i].scrollX=screenSections[i].scrollY=0;
        screenSections[i].flags=SCT_PRIORITY_BG;
    }
    screenSections[0].height=0;
    screenSections[1].height=Z_DISPLAY_HEIGHT;
    Fill(0,0,VRAM_TILES_H,VRAM_TILES_V,13);
}
static void setoverlay(uint8_t height){
    screenSections[0].height=TILE_HEIGHT*height;
    screenSections[0].vramBaseAdress=vram;
    screenSections[1].height=Z_DISPLAY_HEIGHT-TILE_HEIGHT*height;
    /* Keep the simulation/map's original two-player VRAM origin. */
    screenSections[1].vramBaseAdress=vram+VRAM_TILES_H*(height==1?world.mains.players:height);
}
void ZPresentationBegin(void){
    hud_valid=0;
    zombie_draw_start=0;
    SetFontTilesIndex(116);
    InitMusicPlayer(patches);
    SetSpritesTileTable(graveyard_sprites);
    SetSpritesOptions(SPR_OVERFLOW_ROTATE);
    screenSections[0].flags=SCT_PRIORITY_BG;
    screenSections[1].flags=SCT_PRIORITY_SPR;
    screenSections[0].tileTableAdress=tiles;
    screenSections[1].tileTableAdress=tiles;
    z_redraw=1;
    ZPresent();
}
void ZPresent(void){
    MainStruct local;
    MainStruct *m=&world.mains;
    if(z_online){
        ZViewForPlayer(&local,0);m=&local;
        z_camera_x=m->x.p*48+m->x.s;z_camera_y=m->y.p*32+m->y.s;
    }else z_camera_x=z_camera_y=0;
    present_map(m);
    setoverlay(!z_online&&(world.game.flags&GAMEPAUSED)&&world.players[0].life<=0?3:1);
    screenSections[1].scrollX=m->x.s;screenSections[1].scrollY=m->y.s;
    if(z_online)online_hud();
    else if(m->players==2)multidrawoverlay(&world.game,world.players);
    else drawoverlay(&world.game,world.players);
    for(uint8_t i=0;i<(z_online?6:11);i++)sprites[i].tileIndex=world.picture[i];
    present_picture();
    if(z_mouse_active){
        sprites[31].tileIndex=Z_CURSOR_TILE;
        sprites[31].x=z_mouse_x-3;
        sprites[31].y=z_mouse_y-4;
    }
}
