/* Exercise the actual static game UI with simulated kernel input and VRAM. */
#include <stdio.h>
#define main backgammon_main
#include "../Backgammon.c"
#undef main
BGNetwork bgNet;
static u8 fakeNetCommand,fakeNetCount;
static u8 fakeNetPayload[12];
uint8_t BGNet_Connect(void) { bgNet.enabled=1; return 1; }
uint8_t BGNet_Request(uint8_t command,uint8_t count,const uint8_t *moves) {
    if(count) memcpy(fakeNetPayload,moves,count*3);
    fakeNetCommand=command; fakeNetCount=count; return 1;
}
void BGNet_Tick(void) {}

static void snapshot(const char *path) {
    FILE *f=fopen(path,"wb"); assert(f);
    fprintf(f,"P6\n256 224\n255\n");
    for(unsigned y=0;y<224;y++) for(unsigned x=0;x<256;x++) {
        u8 v=testTiles[testVram[(y/8)*32+x/8]*64+(y%8)*8+x%8];
        for(u8 i=0;i<9;i++) if(!(sprites[i].flags&SPRITE_OFF) && x>=sprites[i].x && x<sprites[i].x+8u && y>=sprites[i].y && y<sprites[i].y+8u) {
            u8 pixel=sprite_tiles[sprites[i].tileIndex*64+(y-sprites[i].y)*8+x-sprites[i].x];
            if(pixel!=204) v=pixel;
        }
        fputc((v&7)*255/7,f); fputc(((v>>3)&7)*255/7,f); fputc((v>>6)*255/3,f);
    }
    fclose(f);
}
static void release(void) {
    fakePad[0]=fakePad[1]=fakeMotion[0]=fakeMotion[1]=0; input();
}
int main(void) {
    MapSprite(0,pointer_map); MapSprite(1,selection_map);
    for(u8 i=0;i<9;i++) sprites[i].flags=SPRITE_OFF;
    release(); fakePad[0]=BTN_A; title();
    assert(testVram[1*32+1]==96 && testVram[23*32+30]==96);
    snapshot("default/title-preview.ppm");
    release(); fakePad[0]=BTN_A; assert(pauseMenu()==0);
    snapshot("default/pause-preview.ppm");
    release(); fakePad[0]=BTN_A; help(); snapshot("default/help-preview.ppm");
    for(u8 port=0;port<2;port++) {
        release(); mouseX=128; mouseY=96;
        fakePad[port]=MOUSE_SIGNATURE|BTN_MOUSE_LEFT;
        fakeMotion[port]=0x8304; /* right four, up three (sign magnitude). */
        input(); assert(hasMouse && mousePressed==1 && mouseX==132 && mouseY==93);
        assert(sprites[0].x==132 && sprites[0].y==93 && sprites[0].flags==0);
        assert(fakeSamples==64 && fakeDelays==18+32*34);
        fakeMotion[port]=0; input(); assert(mousePressed==0);
        fakePad[port]=MOUSE_SIGNATURE|BTN_MOUSE_RIGHT; input(); assert(cancel());
    }
    release(); fakePad[0]=0xffff; fakePad[1]=0xffff; input(); assert(!hasMouse && !pressed);
    assert(fakeSamples==32 && joypad1_status_hi==0 && joypad2_status_hi==0);
    release(); fakePad[0]=BTN_A|BTN_RIGHT; fakePad[1]=MOUSE_SIGNATURE|BTN_MOUSE_LEFT;
    fakeMotion[1]=0x027f; input();
    assert(pressed==(BTN_A|BTN_RIGHT) && mousePressed==1 && hasMouse);
    assert(joypad1_status_lo==(BTN_A|BTN_RIGHT) && joypad2_status_hi==0x027f);
    release(); assert(fakeSamples==32 && fakeDelays==9+16*34 && !hasMouse);
    assert(joypad2_status_hi==0 && sprites[0].flags==SPRITE_OFF);
    mouseX=2; mouseY=198;
    fakePad[0]=MOUSE_SIGNATURE; fakeMotion[0]=0x7fff;
    input(); assert(mouseX==0 && mouseY==223);
    fakeMotion[0]=0xff7f;
    input(); assert(mouseX==127 && mouseY==96);
    fakeMotion[0]=0x007f; input(); input(); assert(mouseX==255);
    release();
    fakePad[0]=BTN_START|BTN_SELECT|BTN_Y|BTN_B; input(); assert(fakeResets==1);
    release(); mouseX=48; mouseY=80; fakePad[0]=MOUSE_SIGNATURE|BTN_MOUSE_LEFT;
    u8 row=0; assert(menuInput(&row,4,8)==1 && row==1);
    release(); mouseX=250; mouseY=80; fakePad[0]=MOUSE_SIGNATURE|BTN_MOUSE_LEFT;
    assert(menuInput(&row,4,8)==-1); /* Border/outside clicks cannot activate. */
    release(); BG_NewGame(&game); game.turn=0; BG_SetDice(&game,6,1); updateMoves();
    cursor=slotForPoint(1); activate(); assert(notice==1 && selected==255);
    cursor=slotForPoint(moves[0].src); activate(); assert(selected!=255 && notice==0);
    refresh(); snapshot("default/move-preview.ppm");
    assert(sprites[1].flags==0 && sprites[4].flags==0);
    banner(PSTR("Game paused")); assert(sprites[1].flags==SPRITE_OFF); refresh();
    activate(); assert(selected==255); /* Click selected source to cancel. */
    phase=ROLL; refresh(); snapshot("default/roll-preview.ppm");
    phase=PASS; refresh(); phase=WON; result=2; refresh();
    /* Effects are connected to actions and can be muted. */
    soundEnabled=1; unsigned fxBefore=fakeFxCalls; sound(FX_MOVE);
    assert(fakeFxCalls==fxBefore+1 && fakeLastFx==FX_MOVE);
    soundEnabled=0; sound(FX_HIT); assert(fakeFxCalls==fxBefore+1); soundEnabled=1;
    InitMusicPlayer(audioPatches); SetMasterVolume(150); assert(fakeVolume==150);
    /* Undo a hit restores both checkers and the consumed die. */
    release(); computer[0]=computer[1]=0; undoCount=0;
    memset(&game,0,sizeof(game)); game.point[0][8]=1; game.point[0][0]=14;
    game.point[1][5]=1; game.point[1][19]=14; BG_SetDice(&game,3,1); updateMoves();
    BGState saved=game; BGMove hit={8,5,0,1};
    playMove(hit); assert(undoCount==1 && game.point[1][25]==1);
    assert(fakeLastFx==FX_HIT && undoMove()); assert(memcmp(&saved,&game,sizeof(game))==0);
    /* A winning move is reversible until explicitly committed, with no score
       award before confirmation. Committing prevents undo across turns. */
    memset(&game,0,sizeof(game)); game.point[0][1]=1; game.point[0][0]=14;
    game.point[1][19]=15; game.dice[0]=1; game.dice[1]=2; game.remaining[0]=1;
    updateMoves(); u16 score=scores[0]; saved=game;
    playMove(moves[0]); assert(phase==COMMIT && scores[0]==score && game.turn==0);
    snapshot("default/commit-preview.ppm");
    assert(undoMove() && memcmp(&game,&saved,sizeof(game))==0);
    playMove(moves[0]); commitTurn();
    assert(phase==WON && scores[0]==score+cube*2 && !undoMove());
    /* Four doubles can all be taken back without losing the original roll. */
    memset(&game,0,sizeof(game)); game.point[0][25]=4; game.point[0][0]=11;
    game.point[1][1]=15; BG_SetDice(&game,3,3); updateMoves(); saved=game;
    for(u8 i=0;i<4;i++) playMove(moves[0]);
    assert(phase==COMMIT && undoCount==4);
    for(u8 i=0;i<4;i++) assert(undoMove());
    assert(memcmp(&saved,&game,sizeof(game))==0 && !undoCount);
    commitTurn(); assert(game.turn==1 && phase==ROLL && !undoMove());
    BG_NewGame(&game); game.turn=0; BG_SetDice(&game,6,1); updateMoves();
    /* Each point's number is drawn in its own rail; selection has an outline. */
    cursor=slotForPoint(moves[0].src); activate(); refresh();
    assert(testVram[1*32+3]==pgm_read_byte(game_glyphs+'1'-32));
    snapshot("default/polished-board-preview.ppm");
    /* Background polls must not overwrite the unsubmitted local draft. */
    bgNet.enabled=bgNet.joined=1; bgNet.lastCommand=bgNet.replyCommand=NET_STATE;
    memset(bgNet.data,0,sizeof(bgNet.data)); bgNet.data[0]=2; bgNet.data[3]=255;
    bgNet.data[5]=1; bgNet.data[6]=2; bgNet.data[8]=3; bgNet.data[9]=42;
    BG_NewGame(&saved); BG_SetDice(&saved,6,1);
    memcpy(bgNet.data+19,saved.point,52); memcpy(bgNet.data+11,saved.dice,2); memcpy(bgNet.data+13,saved.remaining,2);
    onlineForce=1; applyOnline(); assert(onlineRevision==42 && phase==MOVE);
    playMove(moves[0]); BGState draft=game; u8 drafted=undoCount;
    applyOnline(); assert(undoCount==drafted && memcmp(&game,&draft,sizeof(game))==0);
    while(phase==MOVE) playMove(moves[0]);
    commitTurn(); assert(fakeNetCommand==NET_TURN && fakeNetCount==undoCount);
    assert(!memcmp(fakeNetPayload,onlineMoves,undoCount*3));
    onlineForce=1; applyOnline(); assert(!undoCount && memcmp(&game,&saved,sizeof(game))==0);
    bgNet.enabled=0;
    bgNet.queued=1; bgNet.queuedCommand=NET_STATE; assert(!netLocked());
    bgNet.queuedCommand=NET_TURN; assert(netLocked()); bgNet.queued=0;
    scores[0]=scores[1]=65535; refresh();
    puts("PASS: direct mouse polling, sound/mute, outlines, undo hits/doubles/wins, turn confirmation and UI rendering");
    return 0;
}
