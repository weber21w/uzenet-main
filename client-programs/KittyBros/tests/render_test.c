/* Exercise the production renderer and export native framebuffer samples.
 * This is a host renderer check, not an AVR cycle/emulator test. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define main uzebox_game_main
#include "../KittyBros.c"
#undef main

#include "../kitty_view.h"
#include "../kitty_mode13/video.c"
uint8_t vram[KB_VIEW_COLS*KB_VIEW_ROWS],ram_tiles[RAM_TILES_COUNT*32],palette[256];
struct BgRestoreStruct ram_tiles_restore[RAM_TILES_COUNT];
uintptr_t sprites_tile_banks[4];
static uint8_t pixels[KB_VIEW_WIDTH*KB_VIEW_HEIGHT];
static const char *bgTiles;
static int coverage;
static unsigned clears,writes;
static uint16_t videoFrame;
static uint8_t mapped(uint8_t logical) { return pgm_read_byte(&kitty_tile_map[logical]); }
static uint8_t baseTileId(uint8_t x,uint8_t y) { return mapped(baseTile(x,y)); }
static uint8_t worldTile(uint8_t x,uint8_t y) {
    assert(x>=1 && x<=30 && y<KB_VIEW_ROWS);
    uint8_t bt=vram[y*KB_VIEW_COLS+x-1];
    if(bt<128) { assert(bt<free_tile_index); bt=ram_tiles_restore[bt].tileIndex; }
    return bt-128;
}
void SetTile(uint8_t x,uint8_t y,uint8_t t) {
    assert(x<KB_VIEW_COLS && y<KB_VIEW_ROWS && t<sizeof(tiles)/32);
    vram[y*KB_VIEW_COLS+x]=128+t; writes++;
}
void ClearVram(void) { memset(vram,128,sizeof(vram)); clears++; }
uint8_t GetTile(uint8_t x,uint8_t y) {
    assert(x<KB_VIEW_COLS && y<KB_VIEW_ROWS && vram[y*KB_VIEW_COLS+x]>=128);
    return vram[y*KB_VIEW_COLS+x]-128;
}
void SetTileTable(const char *p) { bgTiles=p; }
void SetSpritesTileTable(const char *p) { sprites_tile_banks[0]=(uintptr_t)p; }
void CopyTileToRam(uint8_t rom,uint8_t ram) {
    assert(rom<sizeof(tiles)/32 && ram<RAM_TILES_COUNT);
    memcpy(ram_tiles+ram*32,bgTiles+rom*32,32);
}
void SetMixerWave(uint8_t c,uint8_t v) { (void)c; (void)v; }
void SetMixerNote(uint8_t c,uint8_t v) { (void)c; (void)v; }
void SetMixerVolume(uint8_t c,uint8_t v) { (void)c; (void)v; }
void WaitVsync(uint8_t n) { (void)n; }
void SetRenderingParameters(uint8_t first,uint8_t lines) { (void)first; (void)lines; }
uint16_t ReadJoypad(uint8_t n) { (void)n; return 0; }
#if KITTY_NETWORK
static uint8_t previewTestTransport,previewTestSeat,previewTestCount,previewTestPads[5][2];
static uint8_t previewTestLocal=1,previewTestPlayers=4;
#ifndef KITTY_REAL_NETWORK
static uint8_t previewTestDrop,previewTestActive=1;
#endif
#ifndef KITTY_REAL_NETWORK
void kn_begin(uint8_t setup[25],uint8_t local,uint8_t total) { (void)setup; (void)local; (void)total; }
void kn_poll(void) {}
uint8_t kd_profile_copy(uint8_t out[10]) { (void)out;return 0; }
uint8_t kr_begin(uint8_t out[10],uint8_t second) { (void)out;(void)second;return 0; }
uint8_t kr_action(void) {return 0;}
uint8_t *kr_data(void) {return NULL;}
uint8_t kr_peer(void) {return 0;}
uint8_t kr_ready(void) {return 0;}
uint8_t kr_known(void) {return 0;}
uint8_t kr_all(void) {return 0;}
void kr_input(uint8_t start) {(void)start;}
void kr_next(uint8_t changed) {(void)changed;}
void kr_end(void) {}
void kr_handoff(void) {}
uint8_t kr_glyph(uint8_t ch) {
    if(ch>='a' && ch<='z')return ch-32;
    if(ch>127 || !ch)return '-';
    return ch;
}
uint8_t kn_dropin(void) { return previewTestDrop; }
uint8_t kn_active(void) { return previewTestActive; }
uint8_t kn_sync_action(void) { return 0; }
uint16_t kn_sync_offset(void) { return 0; }
uint8_t *kn_sync_data(void) { return NULL; }
void kd_sync_begin(uint16_t size) { (void)size; }
void kd_sync_next(uint8_t valid) { (void)valid; }
void kn_close(void) {}
uint8_t kn_phase(void) { return previewTestTransport==1?KN_RUN:KN_OFF; }
uint8_t kn_error(void) { return 0; }
uint8_t kn_room_ready(void) { return 0; }
uint8_t kn_seat(void) { return previewTestSeat; }
uint8_t kn_local_port(uint8_t seat) { return seat>=previewTestSeat && seat<previewTestSeat+previewTestLocal?seat-previewTestSeat:255; }
uint8_t kn_local_count(void) { return previewTestLocal; }
uint8_t kn_player_count(void) { return previewTestPlayers; }
uint8_t kn_hash_due(void) { return 0; }
uint8_t kn_preview_count(void) { return previewTestCount; }
uint8_t kn_preview_prefix(void) { return 0; }
uint8_t kn_preview_input(uint8_t index,uint8_t port) { return previewTestPads[index][port]; }
void kn_inputs(uint8_t pads[4]) { memset(pads,0,4); }
void kn_stepped(void) {}
uint8_t kn_advance(const uint8_t local[2],uint32_t hash) { (void)local; (void)hash; return 0; }
#endif
void kl_begin(uint8_t role,uint16_t session) { (void)role; (void)session; }
void kl_close(void) {}
void kl_poll(void) {}
uint8_t kl_phase(void) { return previewTestTransport==2?KL_RUNNING:KL_OFF; }
uint8_t kl_seat(void) { return previewTestSeat; }
uint8_t kl_preview_count(void) { return previewTestCount; }
uint8_t kl_preview_input(uint8_t index,uint8_t port) { return previewTestPads[index][port]; }
uint8_t kl_tick(const uint8_t local[2],uint8_t all[4]) { (void)local; (void)all; return KL_WAIT; }
#endif
uint16_t GetVsyncCounter(void) { return videoFrame; }
void ProcessSprites(void) {
    for(uint8_t i=0;i<free_tile_index;i++) {
        assert(ram_tiles_restore[i].addr>=vram && ram_tiles_restore[i].addr<vram+sizeof(vram));
        *ram_tiles_restore[i].addr=i; // Mode 13 scanout prolog
    }
    for(int y=0;y<KB_VIEW_HEIGHT;y++) for(int x=0;x<KB_VIEW_WIDTH;x++) {
        uint8_t bt=vram[(y/8)*KB_VIEW_COLS+x/8];
        const uint8_t *row=bt<128?ram_tiles+bt*32:(const uint8_t *)bgTiles+(bt-128)*32;
        uint8_t pair=row[(y%8)*4+(x%8)/2];
        pixels[y*KB_VIEW_WIDTH+x]=palette[pair+(x&1)];
    }
    coverage=free_tile_index; assert(coverage<=RAM_TILES_COUNT);
    KittyRestoreScanout(); // physical scanout leaves logical backgrounds repaired
}
static void save(const char *path) {
    FILE *f=fopen(path,"wb"); assert(f);
    fprintf(f,"P6\n%d %d\n255\n",KB_VIEW_WIDTH,KB_VIEW_HEIGHT);
    for(unsigned i=0;i<sizeof(pixels);i++) {
        uint8_t v=pixels[i];
        fputc((v&7)*255/7,f); fputc(((v>>3)&7)*255/7,f); fputc((v>>6)*255/3,f);
    }
    fclose(f);
}
#ifdef KITTY_RENDER_ALLOCATION_TEST
static uint8_t coveredRect(int x,int y,int h) {
    for(int cy=y/8;cy<=(y+h-1)/8;cy++) for(int cx=x/8;cx<=(x+7)/8;cx++) {
        uint8_t found=0;
        for(uint8_t i=0;i<free_tile_index;i++)
            if(ram_tiles_restore[i].addr==&vram[cy*30+cx]) found=1;
        if(!found) return 0;
    }
    return 1;
}
static void allocationTest(void) {
    SetPalette(kitty_palette,15); SetTileTable(tiles); SetSpritesTileTable(cat_sprites);
    newGame(4); players=4; mode=PLAY; ticks=0;
    cats[0].invulnerable=cats[1].invulnerable=0;
    unsigned cases=0,maxTiles=0;
    for(int dy=0;dy<8;dy++) for(int dx=0;dx<8;dx++) {
        cats[0].body=(Body){(16+dx)*16,(40+dy)*16,16,0,0};
        cats[1].body=(Body){(56+dx)*16,(88+dy)*16,-16,0,0};
        cats[2]=cats[0]; cats[3]=cats[1];
        cats[2].body.y=cats[3].body.y=(168+dy)*16;
        for(int i=0;i<4;i++) enemies[i]=(Enemy){.body={(96+i*32+dx)*16,(136+dy)*16,16,0,0},.active=1,.kind=RAT,.direction=1};
        hazards[0]=(Hazard){.x=(120+dx)*16,.y=(185+dy)*16,.active=1};
        hazards[1]=(Hazard){.x=(184+dx)*16,.y=(73+dy)*16,.active=1};
        sparkles[0].x=41+dx; sparkles[0].y=67+dy; sparkles[0].time=18;
        sparkles[1].x=177+dx; sparkles[1].y=99+dy; sparkles[1].time=18;
        uint16_t seen=0;
        for(int parity=0;parity<2;parity++) {
            RestoreBackground(); arena(); videoFrame=parity;
            drawActors(); ProcessSprites();
            if((unsigned)coverage>maxTiles) maxTiles=coverage;
            uint16_t visible=0;
            for(int i=0;i<4;i++) {
                const Cat *c=&cats[i];
                if(coveredRect(c->body.x/16-8,c->body.y/16,16)) visible|=1<<i;
                if(coveredRect(enemies[i].body.x/16-8,enemies[i].body.y/16,16)) visible|=1<<(4+i);
            }
            for(int i=0;i<2;i++) {
                if(coveredRect(hazards[i].x/16-12,hazards[i].y/16-4,8)) visible|=1<<(8+i);
                if(coveredRect((sparkles[i].x&248)-8,sparkles[i].y&248,8)) visible|=1<<(10+i);
            }
            uint16_t firstParity=parity?0xaaa:0x555;
            assert((visible&firstParity)==firstParity);
            seen|=visible;
            if(dx==1 && dy==1) {
                printf("  %s parity=%d tiles=%d fully-covered-mask=%03x\n",KITTY_SPRITE_PARITY_ONLY?"parity-only":"priority",parity,coverage,visible);
                save(KITTY_SPRITE_PARITY_ONLY?
                    (parity?"build/four-cat-parity-odd.ppm":"build/four-cat-parity-even.ppm"):
                    (parity?"build/four-cat-priority-odd.ppm":"build/four-cat-priority-even.ppm"));
            }
            cases++;
        }
        assert(seen==0xfff); /* Every whole object gets covered within two frames. */
    }
    assert(maxTiles==(KITTY_SPRITE_PARITY_ONLY?29:56));
    printf("PASS: %u four-cat/four-enemy/fireball/sparkle alignment frames, max %u RAM tiles, every slot covered within two frames (%s)\n",cases,maxTiles,KITTY_SPRITE_PARITY_ONLY?"parity-only":"alternating priority");
}
#endif
#if KITTY_NETWORK
static void predictionTest(void) {
    beginPlay(4); previewTestTransport=1; previewTestSeat=3;
    previewTestCount=4; previewAge=0; previewSample(KN_RIGHT|KN_JUMP,0);
    for(uint8_t k=0;k<5;k++) previewTestPads[k][0]=KN_RIGHT|KN_JUMP;
    cats[3].body=(Body){80*16,184*16,0,0,1};
    uint32_t hash=gameHash(); Cat confirmed=cats[3],view;
    uint8_t fx=soundEvent,flash=flashTimer;
    assert(previewCat(0,&view)==&cats[0]);
    assert(previewCat(3,&view)==&view && view.body.y<confirmed.body.y);
    Cat expected=confirmed;
    for(uint8_t k=0;k<3;k++) moveCatMotion(&expected,BTN_RIGHT|BTN_A,0);
    assert(!memcmp(&expected,&view,sizeof view));
    assert(gameHash()==hash && !memcmp(&confirmed,&cats[3],sizeof confirmed));
    assert(soundEvent==fx && flashTimer==flash);
    // Stop at platform undersides and the bell without triggering their effects.
    cats[3].body=(Body){80*16,160*16,16,-64,0}; cats[3].rise=1;
    hash=gameHash(); flash=flashTimer; fx=soundEvent;
    previewCat(3,&view);
    assert(view.body.y>=160*16 && gameHash()==hash && flashTimer==flash && soundEvent==fx);
    cats[3].body=(Body){124*16,185*16,0,-64,0}; cats[3].rise=1;
    hash=gameHash(); previewCat(3,&view); assert(gameHash()==hash && soundEvent==fx);
    // The next preview always rebases on authoritative corrections.
    cats[3].body.x=200*16; previewSample(0,0); previewTestCount=0;
    assert(previewCat(3,&view)==&view && view.body.x>=199*16);
    paused=1; assert(previewCat(3,&view)==&cats[3]); paused=0;
    previewAge=8; assert(previewCat(3,&view)==&cats[3]); previewAge=0;
    cats[3].death=1; assert(previewCat(3,&view)==&cats[3]); cats[3].death=0;
    cats[3].respawn=1; assert(previewCat(3,&view)==&cats[3]); cats[3].respawn=0;
    previewSample(KN_START,0); assert(previewCat(3,&view)==&cats[3]);
    // Both online/cable pairs preview two physical ports and leave remote cats alone.
    for(uint8_t transport=1;transport<=2;transport++)
    for(uint8_t seat=0;seat<=2;seat+=2) {
        beginPlay(4); previewTestTransport=transport; previewTestLocal=2; previewTestSeat=seat;
        previewAge=0; previewTestCount=2;
        for(uint8_t k=0;k<2;k++) { previewTestPads[k][0]=KN_LEFT; previewTestPads[k][1]=KN_RIGHT; }
        previewSample(KN_LEFT,KN_RIGHT); hash=gameHash();
        assert(previewCat(seat,&view)==&view && view.body.x<cats[seat].body.x);
        assert(previewCat(seat+1,&view)==&view && view.body.x>cats[seat+1].body.x);
        assert(previewCat(seat^2,&view)==&cats[seat^2] && gameHash()==hash);
    }
    previewTestLocal=1; previewTestTransport=previewTestCount=0; beginPlay(1);
    puts("PASS: display prediction, both cable/online pairs and ports, online P4, correction, stall/pause/death guards and no shared-world effects");
}
static void predictionPolishTest(void) {
    beginPlay(4); previewTestTransport=1; previewTestSeat=0;
    previewTestCount=2; previewAge=0; previewSample(KN_RIGHT,0);
    for(uint8_t k=0;k<2;k++) previewTestPads[k][0]=KN_RIGHT;
    cats[0].body=(Body){80*16,184*16,16,0,1}; cats[0].stage=3;
    Cat view;
    previewCat(0,&view); // Record the exact next two queued movement poses.
    ticks=previewSmooth[0].next; cats[0].body.x=79*16;
    uint32_t hash=gameHash(); previewConfirmed();
    assert(previewSmooth[0].offset==32 && previewSmooth[0].steps==2 && gameHash()==hash);
    Cat raw=cats[0];
    for(uint8_t k=0;k<3;k++) moveCatMotion(&raw,BTN_RIGHT,0);
    previewCat(0,&view); assert(view.body.x==raw.body.x+32);
    previewCat(0,&view); assert(view.body.x==raw.body.x+16);
    previewCat(0,&view); assert(view.body.x==raw.body.x && gameHash()==hash);
    // New movement remains immediate; jumping cancels positional smoothing.
    previewSmooth[0].offset=64; previewSmooth[0].steps=2;
    previewSample(KN_RIGHT|KN_JUMP,0);
    previewCat(0,&view); assert(view.body.y<cats[0].body.y && !previewSmooth[0].steps);
    previewSample(KN_RIGHT,0);
    // Large errors, vertical changes and seam-crossing errors snap.
    for(uint8_t kind=0;kind<3;kind++) {
        PreviewSmooth *s=&previewSmooth[0];
        *s=(PreviewSmooth){.next=ticks,.x={80*16,0},.y={184,0},.offset=32,.steps=2,.flags=1};
        cats[0].body=(Body){kind==2?255*16:80*16,kind==1?136*16:184*16,16,0,1};
        if(kind==0) s->x[0]=100*16;
        if(kind==2) s->x[0]=0;
        previewConfirmed(); assert(!s->steps && !s->offset);
    }
    PreviewSmooth *s=&previewSmooth[0];
    view=cats[0]; view.body=(Body){104*16,40*16,16,0,1};
    *s=(PreviewSmooth){.offset=96,.steps=2};
    previewCorrect(&view,s); assert(view.body.x==104*16 && !s->steps); // Ledge edge.
    view.body=(Body){255*16,184*16,16,0,1};
    *s=(PreviewSmooth){.offset=32,.steps=2};
    previewCorrect(&view,s); assert(view.body.x==255*16 && !s->steps); // Arena seam.
    view.body=(Body){144*16,40*16,16,0,1};
    *s=(PreviewSmooth){.offset=-96,.steps=2};
    previewCorrect(&view,s); assert(view.body.x==144*16 && !s->steps); // Other ledge edge.
    view.body=(Body){1*16,184*16,16,0,1};
    *s=(PreviewSmooth){.offset=-32,.steps=2};
    previewCorrect(&view,s); assert(view.body.x==1*16 && !s->steps);
    *s=(PreviewSmooth){.offset=32,.steps=2}; previewAge=8;
    assert(previewCat(0,&view)==&cats[0] && !s->steps && !s->offset);
    // Walk animation advances on the video clock while canonical ticks hold.
    beginPlay(4); previewAge=0; previewSample(KN_RIGHT,0);
    cats[0].body=(Body){80*16,184*16,16,0,1}; cats[0].stage=3; cats[2].lives=0;
    renderedMode=255; videoFrame=0; renderFrame(); ProcessSprites();
    static uint8_t priorPixels[sizeof pixels]; memcpy(priorPixels,pixels,sizeof pixels);
    hash=gameHash(); uint16_t fixedTicks=ticks;
    videoFrame=8; renderFrame(); ProcessSprites();
    assert(memcmp(priorPixels,pixels,sizeof pixels) && ticks==fixedTicks && gameHash()==hash);
    previewTestTransport=0; videoFrame=0; renderFrame(); ProcessSprites();
    memcpy(priorPixels,pixels,sizeof pixels);
    videoFrame=8; renderFrame(); ProcessSprites();
    assert(!memcmp(priorPixels,pixels,sizeof pixels)); // Confirmed animation still uses game ticks.
    for(uint8_t seat=0;seat<=2;seat+=2) {
        beginPlay(4); previewTestTransport=2; previewTestSeat=seat; previewAge=0;
        previewSample(KN_RIGHT,KN_LEFT);
        for(uint8_t k=0;k<2;k++) { previewTestPads[k][0]=KN_RIGHT; previewTestPads[k][1]=KN_LEFT; }
        cats[seat].body=(Body){80*16,184*16,16,0,1}; cats[seat].stage=3;
        cats[seat+1].body=(Body){200*16,184*16,-16,0,1}; cats[seat+1].stage=3;
        previewCat(seat,&view); previewCat(seat+1,&view);
        ticks=previewSmooth[0].next;
        cats[seat].body.x=previewSmooth[0].x[0]-16;
        cats[seat+1].body.x=previewSmooth[1].x[0]-16;
        hash=gameHash(); previewConfirmed();
        assert(previewSmooth[0].offset==16 && previewSmooth[1].offset==16 && gameHash()==hash);
    }
    previewTestLocal=1; previewTestTransport=previewTestCount=0; beginPlay(1);
    puts("PASS: correction decay, immediate jump, vertical/large/wrap/ledge guards, video-clock animation and unchanged shared state");
}
#endif
static void snapshotTest(void) {
    beginHumans(1);assignCat(0,1);
    cats[2].score=24680;cats[2].lives=2;cats[3].score=13579;
    mode=NEXT;transition=73;paused=1;ticks=65530;
    Cat original[4];memcpy(original,cats,sizeof cats);
    snapshotPrepare(3);
    assert(ownedCat(0,0)==0 && ownedCat(0,1)==1 && ownedCat(1,0)==2);
    assert(!memcmp(original,cats,sizeof cats));
    uint32_t expected=gameHash();
    uint8_t image[KITTY_SNAPSHOT_BYTES];
    for(unsigned offset=0;offset<sizeof image;offset+=16)snapshotRead(offset,image+offset);
    assert(!memcmp(image,"KBD1",4));
    image[4]^=1;assert(!snapshotWrite(0,image));image[4]^=1;
    image[8]^=16;assert(!snapshotWrite(0,image));image[8]^=16;
    beginHumans(1);
    for(unsigned offset=0;offset<sizeof image;offset+=16)assert(snapshotWrite(offset,image+offset));
    assert(gameHash()==expected && paused && mode==NEXT && transition==73 && ticks==65530);
    assert(!memcmp(original,cats,sizeof cats));
    startGuard=128;resetJoinView();
    assert(startGuard==131 && gameHash()==expected); // Preserve ownership, suppress held Start after neutral prefix.
    snapshotPrepare(15); // Only the remaining bot may be claimed; the fourth console watches.
    assert(ownedCat(2,0)==3 && ownedCat(3,0)==255 && botHumanMask==15);
    assert(!memcmp(original,cats,sizeof cats));
    beginHumans(1);image[16]^=1;
    for(unsigned offset=0;offset<sizeof image-16;offset+=16)assert(snapshotWrite(offset,image+offset));
    assert(!snapshotWrite(sizeof image-16,image+sizeof image-16));image[16]^=1;
    beginPlay(4);
    puts("PASS: frozen snapshot roundtrip, paused/transition/tick-wrap state, fingerprint/length/CRC rejection, ownership preservation and full-room spectators");
}
static void botTest(void) {
    beginHumans(1);
    assert(playerCount==4 && players==4 && botHumanMask==1 && !botInputs);
    memset(enemies,0,sizeof(enemies)); memset(hazards,0,sizeof(hazards));
    cats[1].body=(Body){40*16,184*16,0,0,1}; cats[1].invulnerable=0;
    enemies[0]=(Enemy){.body={80*16,184*16,0,0,1},.active=ACTOR_WALK,.kind=RAT,.stun=100};
    assert(botThink(1)==KN_RIGHT); // Pursue a flipped enemy.
    cats[1].body.x=76*16; enemies[0].body.x=76*16; enemies[0].body.y=136*16; enemies[0].stun=0;
    assert(botThink(1)&KN_JUMP); // Bump an active enemy from below.
    enemies[0].stun=100;
    assert(botThink(1)==KN_RIGHT); // Route around the ledge to reach the flipped enemy.
    cats[1].body.x=100*16;
    assert(botThink(1)&KN_JUMP); // Jump beside its edge.
    cats[1].body=(Body){80*16,136*16,0,0,1}; enemies[0].body.y=184*16;
    assert(botThink(1)==KN_RIGHT); // Walk off the nearest edge to descend.
    cats[1].body=(Body){60*16,184*16,0,0,1}; bonus=1; bonusMask=1<<8;
    assert(botThink(1)==KN_LEFT); // Collect remaining bonus coins.
    bonus=0; hazards[0]=(Hazard){.x=74*16,.y=184*16,.active=1};
    uint8_t pad=botThink(1); assert((pad&(KN_LEFT|KN_JUMP))==(KN_LEFT|KN_JUMP));
    cats[1].death=1; assert(!botThink(1)); cats[1].death=0;
    cats[1].lives=0; assert(!botThink(1)); cats[1].lives=3;
    uint32_t hash=gameHash();
    for(uint8_t i=0;i<4;i++) for(uint8_t n=0;n<10;n++) assert(!(botThink(i)&~7));
    assert(gameHash()==hash); // Thinking has no gameplay or sound side effects.
    Cat prior=cats[1]; prior.score=12345; cats[1]=prior;
    uint16_t held[4]={0,BTN_START,0,0},pressed[4]={0,BTN_START,0,0};
    startGuard=2; claimLocalBot(held,pressed);
    assert(botHumanMask==1 && !pressed[1]); // Menu Start must be released before takeover.
    held[1]=0; claimLocalBot(held,pressed);
    held[1]=pressed[1]=BTN_START; claimLocalBot(held,pressed);
    assert(botHumanMask==3 && !held[1] && !pressed[1]);
    assert(!memcmp(&prior,&cats[1],sizeof prior)); // Claim preserves lives, score and motion.
    beginHumans(2); assert(botHumanMask==3);
#if KITTY_NETWORK
    previewTestPlayers=2; previewTestLocal=1; previewTestSeat=0; startGuard=0;
    uint8_t local[2]; uint16_t physical[2]={0,BTN_START};
    onlineCapture(physical,local); assert(local[0]==128 && botHumanMask==3);
    onlineCapture(physical,local); assert(local[0]==128); // Holding takeover must not pause.
    physical[1]=0; onlineCapture(physical,local);
    physical[1]=BTN_RIGHT; onlineCapture(physical,local); assert(local[0]==(128|KN_RIGHT<<4));
    physical[1]=BTN_START; onlineCapture(physical,local); assert(local[0]==(128|KN_START));
    paused=1; cats[2].score=54321; prior=cats[2];
    const uint8_t wire[4]={128|KN_RIGHT<<4,0,0,0};
    applyOnlinePads(wire);
    assert(botHumanMask==7 && paused && !memcmp(&prior,&cats[2],sizeof prior));
    assert(onlineLocalPort(2)==1 && onlineLocalPort(3)==255);
    previewTestPlayers=4; previewTestLocal=1; previewTestSeat=0; startGuard=0;
#endif
    static uint32_t hashes[5000];
    SetPalette(kitty_palette,15); SetTileTable(tiles); SetSpritesTileTable(cat_sprites);
    for(uint8_t replay=0;replay<2;replay++) {
        beginHumans(1);
        const uint8_t neutral[4]={0,0,0,0};
        for(unsigned f=0;f<5000;f++) {
            applySessionPads(neutral);
            hash=gameHash();
            if(!replay) hashes[f]=hash; else assert(hashes[f]==hash);
            if(replay && f%7==0) { renderFrame(); assert(gameHash()==hash); }
        }
        assert(wave>=2 && cats[1].score+cats[2].score+cats[3].score>=2400);
    }
    for(uint8_t replay=0;replay<2;replay++) {
        beginHumans(1); ticks=65500;
        const uint8_t neutral[4]={0,0,0,0};
        for(unsigned f=0;f<300;f++) {
            applySessionPads(neutral); hash=gameHash();
            if(!replay) hashes[f]=hash; else assert(hashes[f]==hash);
        }
        assert(ticks<300);
    }
    beginPlay(4);
    puts("PASS: bot behavior/takeover, 5000 identical frames with extra rendering, bots clear wave 1, and deterministic tick wrap");
}
int main(void) {
    snapshotTest();
    botTest();
#if KITTY_NETWORK
    predictionTest();
#endif
#ifdef KITTY_RENDER_ALLOCATION_TEST
    allocationTest(); return 0;
#endif
#if KITTY_NETWORK
    startGuard=3;
    assert(!(captureButtons(BTN_START,1)&KN_START));
    assert(!(captureButtons(BTN_START,2)&KN_START));
    captureButtons(0,1); assert(captureButtons(BTN_START,1)&KN_START);
    assert(!(captureButtons(BTN_START,2)&KN_START));
    captureButtons(0,2); assert(captureButtons(BTN_START,2)&KN_START);
    beginPlay(4);
    uint32_t agreedHash=gameHash(); cats[3].score++;
    assert(gameHash()!=agreedHash); cats[3].score--;
    assert(gameHash()==agreedHash);
    uint8_t ordered[2]={1,2},swapped[2]={2,1};
    assert(hashBytes(1,ordered,2)!=hashBytes(1,swapped,2));
#endif
    catAudioInit();
    assert(!catAudioFrames && !catAudioPriority);
    catAudioPlay(FX_COIN); assert(catAudioFrames==10 && catAudioPriority==1);
    catAudioPlay(FX_HURT); assert(catAudioFrames==27 && catAudioPriority==3);
    catAudioPlay(FX_COIN); assert(catAudioFrames==27 && catAudioPriority==3);
    for(int f=0;f<27;f++) catAudioTick();
    assert(!catAudioFrames && !catAudioPriority);
    catAudioPlay(FX_CLEAR); assert(catAudioFrames==22 && catAudioPriority==2);
    catAudioInit();
    assert(cat_meow[0]==0 && cat_meow[sizeof(cat_meow)-1]==0);
    assert(cat_chirp[0]==0 && cat_chirp[sizeof(cat_chirp)-1]==0);
    assert(cat_yowl[0]==0 && cat_yowl[sizeof(cat_yowl)-1]==0);
    SetPalette(kitty_palette,15); SetTileTable(tiles); SetSpritesTileTable(cat_sprites);
    ClearVram();
#if KITTY_NETWORK
    predictionPolishTest();
#endif
    const uint32_t values[]={0,1,9,10,123456,999999,1000001};
    for(uint8_t i=0;i<sizeof(values)/sizeof(values[0]);i++) {
        number(1,0,values[i],6);
        uint32_t divisor=100000;
        for(uint8_t x=1;x<=6;x++,divisor/=10)
            assert(worldTile(x,0)==mapped(16+(values[i]/divisor)%10));
    }
    number(1,1,123,1); assert(worldTile(1,1)==mapped(19));
    mode=TITLE; renderFrame(); ProcessSprites(); save("build/title-preview.ppm");
    unsigned titleClears=clears,titleWrites=writes;
    renderFrame(); ProcessSprites(); assert(clears==titleClears && writes==titleWrites);
    players=2; renderFrame(); assert(worldTile(9,13)==0 && worldTile(9,15)==mapped(TILE_PAW));
    assert(clears==titleClears && writes==titleWrites+2); players=1;
#if KITTY_NETWORK
    players=3; renderFrame(); assert(worldTile(9,17)==mapped(TILE_PAW));
    mode=CONNECT; renderFrame(); ProcessSprites(); assert(!free_tile_index);
    mode=NET_ERROR; renderFrame(); ProcessSprites(); assert(!free_tile_index);
    mode=TITLE; players=1; renderFrame(); ProcessSprites();
#endif
    newGame(2); players=2; mode=PLAY; ticks=24;
    arena();
    for(uint8_t y=0;y<KB_VIEW_ROWS;y++) for(uint8_t x=1;x<=30;x++)
        assert(worldTile(x,y)==baseTileId(x,y));
    cats[0].invulnerable=cats[1].invulnerable=0;
    cats[0].body=(Body){80*16,184*16,16,0,1};
    cats[1].body=(Body){180*16,88*16,-16,0,1};
    for(int i=0;i<4;i++) enemies[i]=(Enemy){.body={(24+i*60)*16,40*16,16,0,1},.active=1,.kind=i%3,.direction=i&1?-1:1};
    renderFrame(); ProcessSprites(); save("build/game-preview.ppm");
    unsigned playClears=clears,playWrites=writes;
    for(int i=0;i<100;i++) { renderFrame(); ProcessSprites(); }
    assert(clears==playClears && writes==playWrites);
    // Moving tile overlays erase their old cell without rebuilding the level.
    ice=(Ice){.body={80*16,88*16,0,0,0},.active=1};
    renderFrame(); assert(worldTile(10,11)==mapped(TILE_SNOW));
    ice.body.x=88*16; renderFrame();
    assert(worldTile(10,11)==baseTileId(10,11) && worldTile(11,11)==mapped(TILE_SNOW));
    ice.active=0; renderFrame(); assert(worldTile(11,11)==baseTileId(11,11));
    // Independently freezing either segment on a shared row preserves its peer.
    for(uint8_t frozen=0;frozen<PLATFORMS;frozen++) {
        frozenMask=1<<frozen; renderFrame();
        for(uint8_t i=0;i<PLATFORMS;i++) {
            Platform p=platform(i);
            for(uint8_t x=p.left/8;x<p.right/8;x++) if(x>=1 && x<=30)
                assert(worldTile(x,p.top/8)==mapped(i==frozen?TILE_ICE:TILE_LEDGE));
        }
    }
    frozenMask=1<<2; renderFrame(); assert(worldTile(10,13)==mapped(TILE_ICE));
    flashTop=104; flashX=80; flashTimer=2; renderFrame();
    assert(worldTile(10,13)==mapped(TILE_RIPPLE+7));
    assert(worldTile(10,12)==mapped(TILE_RIPPLE+6));
    flashTimer=0; renderFrame(); assert(worldTile(10,13)==mapped(TILE_ICE));
    assert(worldTile(10,12)==baseTileId(10,12));
    frozenMask=0; renderFrame(); assert(worldTile(10,13)==mapped(TILE_LEDGE));
    cats[0].respawn=255; cats[0].body=(Body){112*16,16*16,0,0,1};
    renderFrame(); assert(worldTile(14,4)==mapped(TILE_RESPAWN));
    cats[0].respawn=0; renderFrame();
    assert(worldTile(14,4)==baseTileId(14,4) && worldTile(15,4)==baseTileId(15,4));
    assert(clears==playClears);
    uint16_t frozenTicks=ticks; flashTimer=12;
    paused=1; renderFrame(); ProcessSprites();
    assert(flashTimer==12 && ticks==frozenTicks);
    paused=0; renderFrame();
    for(int x=12;x<18;x++) assert(worldTile(x,11)==baseTileId(x,11));
    mode=NEXT; renderFrame(); ProcessSprites();
    mode=OVER; renderFrame(); ProcessSprites();
    // Every cat/enemy pose and flip must address a valid tile in the table.
    mode=PLAY; paused=0;
    for(int pose=0;pose<6;pose++) {
        RestoreBackground();
        actor(0,&cats[0].body,SP_TABBY+pose*2,0);
        actor(2,&cats[1].body,SP_CREAM+pose*2,SPRITE_FLIP_X);
        ProcessSprites();
    }
    for(int i=0;i<4;i++) enemies[i].stun=100;
    renderFrame(); ProcessSprites();
    for(int i=0;i<4;i++) enemies[i].kind=TOKEN;
    renderFrame(); ProcessSprites();
    // Six disjoint, unaligned 8x16 actors use the full 36-cell upper bound.
    flashTimer=0;
    cats[0].body=(Body){17*16,41*16,0,0,0};
    cats[1].body=(Body){57*16,89*16,0,0,0};
    for(int i=0;i<4;i++) enemies[i].body=(Body){(97+i*32)*16,137*16,0,0,0};
    renderFrame(); ProcessSprites(); assert(coverage==36);
    hazards[0]=(Hazard){.x=44*16,.y=68*16,.active=1};
    hazards[1]=(Hazard){.x=76*16,.y=172*16,.active=1};
    coinBurst(137,65); coinBurst(169,97);
    for(int f=0;f<18;f++) {
        ticks=f; flashTimer=12-f%12; flashTop=104; flashX=80;
        sparkles[0].time=sparkles[1].time=18-f;
        renderFrame(); ProcessSprites(); assert(coverage<=52);
        if(f==5) save("build/effects-preview.ppm");
    }
    hazards[0].active=hazards[1].active=0;
    sparkles[0].time=sparkles[1].time=0; flashTimer=0;
    // Kicked poses remain flipped; all three new splash poses are valid.
    enemies[0]=(Enemy){.body={84*16,140*16,16,0,0},.active=ACTOR_KICKED,.kind=DOG,.direction=1};
    enemies[1]=(Enemy){.body={128*16,200*16,0,0,0},.active=ACTOR_SPLASH,.kind=RAT,.direction=-1};
    enemies[2].active=enemies[3].active=ACTOR_OFF;
    for(int pose=0;pose<3;pose++) {
        enemies[1].hopDelay=SPLASH_FRAMES-pose*5;
        renderFrame(); ProcessSprites();
        if(pose==1) save("build/defeat-preview.ppm");
    }
    wave=2; nextWave(); renderFrame(); ProcessSprites();
    bonusMask&=~1; renderFrame();
    assert(worldTile(pgm_read_byte(&bonusX[0])/8,pgm_read_byte(&bonusY[0])/8)==baseTileId(pgm_read_byte(&bonusX[0])/8,pgm_read_byte(&bonusY[0])/8));
    beginPlay(4); renderFrame(); ProcessSprites(); save("build/four-player-preview.ppm");
    assert(worldTile(1,2)==mapped('P'-32) && worldTile(18,2)==mapped('4'-32));
    uint16_t noPads[4]={0,0,0,0},fourthStart[4]={0,0,0,BTN_START};
    gameStep(noPads,fourthStart); assert(paused);
    gameStep(noPads,fourthStart); assert(!paused);
    cats[0].lives=cats[1].lives=cats[2].lives=0;
    cats[0].death=cats[1].death=cats[2].death=0;
    gameStep(noPads,noPads); assert(mode==PLAY && cats[3].lives);
    beginPlay(4);
    for(uint8_t i=0;i<4;i++) respawn(i);
    ice=(Ice){.body={80*16,88*16,0,0,0},.active=1};
    flashTop=104; flashX=80; flashTimer=8;
    renderFrame(); ProcessSprites(); assert(oldTileCount==15);
    for(uint8_t i=0;i<4;i++) cats[i].respawn=0;
    flashTimer=0; ice.active=0; renderFrame(); ProcessSprites(); assert(!oldTileCount);
#if KITTY_NETWORK
    mode=LINK_MENU; transition=KL_HOST; renderFrame();
    assert(worldTile(8,13)==mapped(TILE_PAW));
    transition=KL_JOIN; renderFrame(); assert(worldTile(8,13)==0 && worldTile(8,15)==mapped(TILE_PAW));
    mode=TITLE; players=4; renderFrame();
    assert(worldTile(9,19)==mapped(TILE_PAW) && worldTile(9,17)==0);
#endif
    puts("PASS: persistent backgrounds, idle zero-write frames, title selection, moving overlays, ice/flash/respawn repair, pause, bonus, pose bounds and coverage");
}
