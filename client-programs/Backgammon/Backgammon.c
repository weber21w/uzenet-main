/* Original game: Olivier Sangala. Uzebox port: Lee Weber.
   Complete board UI and portable rules engine, 2026. */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdlib.h>
#include <string.h>
#include <uzebox.h>
#include "Backgammon.h"
#include "data/graphics.inc"
#include "data/audio.inc"
#include "net/bg_net.h"
#include "net/uzenet_rom_identity.h"
UZENET_ROM_IDENTITY_DEFINE(releaseIdentity,"FNBACKGM",2UL);

enum { ROLL, MOVE, PASS, WON, COMMIT, NET_WAIT, NET_OFFER };
static BGState game;
static BGMove moves[BG_MAX_MOVES];
static u8 moveCount, phase, selected=255, cursor, preferredDie;
static u8 computer[2]={0,1}, messages=1, slowAI=1;
static u8 soundEnabled=1, undoCount;
static BGState undoStates[4];
static u8 onlineMoves[12], onlineForce;
static u16 onlineRevision=0xffff;
static u16 localScores[2];
static u8 onlineMenu(void);
static void onlineQuit(void);
static void applyOnline(void);
static u8 cpuTurn(void) { return !bgNet.enabled && computer[game.turn]; }
static u8 netLocked(void) { return (bgNet.queued && bgNet.queuedCommand!=NET_STATE) || (bgNet.busy && bgNet.lastCommand!=NET_STATE); }
static u8 cube=1, cubeOwner=2, result, aiTimer;
static u8 gameGraphics, notice;
static u16 scores[2], pressed, held;
static u8 mouseButtons, mousePressed, hasMouse, mouseMoved;
static s16 mouseX=128, mouseY=96;
static const char pointer_map[] PROGMEM={1,1,0};
static const char selection_map[] PROGMEM={2,2,9,10,11,12};
static const char flight_maps[2][6] PROGMEM={{2,2,1,2,3,4},{2,2,5,6,7,8}};
static void sound(u8 effect) { if(soundEnabled) TriggerFx(effect,180,true); }
extern u16 joypad1_status_lo, joypad2_status_lo;
extern u16 joypad1_status_hi, joypad2_status_hi;
#ifdef __AVR__
#define Wait200ns() asm volatile("lpm\n\tlpm\n\t")
#endif

/* Direct controller polling, following ../UzeVBP/InputDeviceHandler.
   CONTROLLERS_VSYNC_READ and SNES_MOUSE must both be disabled. */
static void InputDeviceHandler(void) {
    u8 i;
    joypad1_status_lo=joypad2_status_lo=joypad1_status_hi=joypad2_status_hi=0;
    JOYPAD_OUT_PORT|=_BV(JOYPAD_LATCH_PIN);
    for(i=0;i<9;i++) Wait200ns();
    JOYPAD_OUT_PORT&=~_BV(JOYPAD_LATCH_PIN);

    for(i=0;i<16;i++) {
        joypad1_status_lo>>=1; joypad2_status_lo>>=1;
        JOYPAD_OUT_PORT&=~_BV(JOYPAD_CLOCK_PIN);
        if((JOYPAD_IN_PORT&_BV(JOYPAD_DATA1_PIN))==0) joypad1_status_lo|=(1u<<15);
        if((JOYPAD_IN_PORT&_BV(JOYPAD_DATA2_PIN))==0) joypad2_status_lo|=(1u<<15);
        JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);
        for(u8 j=0;j<34;j++) Wait200ns();
    }
    if(joypad1_status_lo==(BTN_START|BTN_SELECT|BTN_Y|BTN_B) ||
       joypad2_status_lo==(BTN_START|BTN_SELECT|BTN_Y|BTN_B)) SoftReset();

    if(!((joypad1_status_lo!=0xffff && (joypad1_status_lo&MOUSE_SIGNATURE)) ||
         (joypad2_status_lo!=0xffff && (joypad2_status_lo&MOUSE_SIGNATURE)))) return;
    for(i=0;i<9;i++) Wait200ns();
    for(i=0;i<16;i++) {
        joypad1_status_hi<<=1; joypad2_status_hi<<=1;
        JOYPAD_OUT_PORT&=~_BV(JOYPAD_CLOCK_PIN);
        if((JOYPAD_IN_PORT&_BV(JOYPAD_DATA1_PIN))==0) joypad1_status_hi|=1;
        if((JOYPAD_IN_PORT&_BV(JOYPAD_DATA2_PIN))==0) joypad2_status_hi|=1;
        JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);
        for(u8 j=0;j<34;j++) Wait200ns();
    }
}

static s16 delta(u8 v) { return (v&128) ? -(s16)(v&127) : (v&127); }
static void input(void) {
    u16 raw[2], motion[2], joy=0;
    u8 buttons=0;
    WaitVsync(1);
    BGNet_Tick();
    InputDeviceHandler();
    raw[0]=joypad1_status_lo; raw[1]=joypad2_status_lo;
    motion[0]=joypad1_status_hi; motion[1]=joypad2_status_hi;
    hasMouse=mouseMoved=0;
    for(u8 p=0;p<2;p++) {
        if((raw[p]&MOUSE_SIGNATURE) && raw[p]!=0xffff) {
            hasMouse=1;
            if(raw[p]&BTN_MOUSE_LEFT) buttons|=1;
            if(raw[p]&BTN_MOUSE_RIGHT) buttons|=2;
            s16 dx=delta(motion[p]&255), dy=delta(motion[p]>>8);
            if(dx || dy) mouseMoved=1;
            mouseX+=dx; mouseY+=dy;
        } else if(raw[p]!=0xffff) joy|=raw[p];
    }
    if(mouseX<0) mouseX=0; if(mouseX>255) mouseX=255;
    if(mouseY<0) mouseY=0; if(mouseY>223) mouseY=223;
    pressed=joy&~held; held=joy;
    mousePressed=buttons&~mouseButtons; mouseButtons=buttons;
    sprites[0].flags=hasMouse ? 0 : SPRITE_OFF;
    sprites[0].x=mouseX; sprites[0].y=mouseY;
}
static u8 confirm(void) { return (pressed&(BTN_A|BTN_START)) || (mousePressed&1); }
static u8 cancel(void) { return (pressed&BTN_B) || (mousePressed&2); }
static void glyph(u8 x,u8 y,char c) {
    if(gameGraphics) {
        u8 index=(u8)c;
        if(index<32 || index>127) index='?';
        SetTile(x,y,pgm_read_byte(game_glyphs+index-32));
    } else PrintChar(x,y,c);
}
static void number(u8 x,u8 y,u16 value,u8 zeropad) {
    char digits[5]; u8 count=0;
    do { digits[count++]='0'+value%10; value/=10; } while(value);
    if(zeropad) while(count<3) digits[count++]='0';
    while(count && x<32) glyph(x++,y,digits[--count]);
}
#define PrintChar glyph
#define PrintByte number
#define PrintInt number
static void text(u8 x,u8 y,const char *s) {
    char c; while(x<(gameGraphics ? 32 : 30) && (c=pgm_read_byte(s++))) glyph(x++,y,c);
}
static void blank(void) { ClearVram(); }
static void centered(u8 y,const char *s) {
    u8 length=0; while(length<28 && pgm_read_byte(s+length)) length++;
    text((32-length)/2,y,s);
}
static void banner(const char *subtitle) {
    gameGraphics=0; SetTileTable((const char *)font_tiles);
    for(u8 i=1;i<=8;i++) sprites[i].flags=SPRITE_OFF;
    blank();
    for(u8 x=2;x<30;x++) { SetTile(x,1,97); SetTile(x,6,97); SetTile(x,23,97); }
    for(u8 y=2;y<23;y++) { SetTile(1,y,98); SetTile(30,y,98); }
    SetTile(1,1,96); SetTile(30,1,96); SetTile(1,6,96); SetTile(30,6,96);
    SetTile(1,23,96); SetTile(30,23,96);
    centered(3,PSTR("BACKGAMMON")); centered(5,subtitle);
}
/* All menus use the same navigation and click handling. A click must hit a row. */
static s8 menuInput(u8 *row,u8 count,u8 firstY) {
    u8 previous=*row;
    input();
    if(pressed&BTN_UP) *row=(*row+count-1)%count;
    if(pressed&(BTN_DOWN|BTN_SELECT)) *row=(*row+1)%count;
    u8 hit=hasMouse && mouseX>=24 && mouseX<240 && mouseY>=firstY*8 && mouseY<(firstY+2*count)*8;
    if(hit && (mouseMoved || (mousePressed&1))) *row=(mouseY/8-firstY)/2;
    if(previous!=*row) sound(FX_MENU);
    for(u8 i=0;i<count;i++) SetTile(3,firstY+2*i,i==*row ? 99 : 0);
    text(4,22,hasMouse ? PSTR("SNES mouse connected      ") : PSTR("Gamepad / no mouse found  "));
    if(cancel()) { sound(FX_MENU); return -2; }
    if((pressed&(BTN_A|BTN_START)) || ((mousePressed&1) && hit)) { sound(FX_SELECT); return *row; }
    return -1;
}
static void options(void) {
    u8 row=0;
    banner(PSTR("Choose players and display"));
    text(5,8,PSTR("Blue player")); text(5,10,PSTR("White player"));
    text(5,12,PSTR("Move hints")); text(5,14,PSTR("Computer pace")); text(5,16,PSTR("Sound")); text(5,18,PSTR("Back"));
    for(;;) {
        text(21,8,computer[0] ? PSTR("CPU  ") : PSTR("Human"));
        text(21,10,computer[1] ? PSTR("CPU  ") : PSTR("Human"));
        text(21,12,messages ? PSTR("On   ") : PSTR("Off  "));
        text(21,14,slowAI ? PSTR("Slow ") : PSTR("Fast "));
        text(21,16,soundEnabled ? PSTR("On   ") : PSTR("Off  "));
        s8 choice=menuInput(&row,6,8);
        if(choice==-2 || choice==5) return;
        if(choice>=0 || (pressed&(BTN_LEFT|BTN_RIGHT))) {
            if(row<2) computer[row]^=1;
            else if(row==2) messages^=1;
            else if(row==3) slowAI^=1;
            else if(row==4) { soundEnabled^=1; SetMasterVolume(soundEnabled ? 150 : 0); sound(FX_SELECT); }
        }
    }
}
static void help(void) {
    banner(PSTR("First to bear off 15 wins"));
    text(2,7,PSTR("Blue: dark  /  White: light"));
    text(2,8,PSTR("Blue 24 to 1; White 1 to 24"));
    text(2,9,PSTR("+ selected / * legal moves"));
    text(2,10,PSTR("1. Select your * checker"));
    text(2,11,PSTR("2. Select a * destination"));
    text(2,12,PSTR("Mouse: left click both times"));
    text(2,14,PSTR("D-pad: cursor  A: select"));
    text(2,15,PSTR("B/right click: cancel/menu"));
    text(2,16,PSTR("Y: undo  L/R: choose die"));
    text(2,18,PSTR("BAR first. All home? Use OFF"));
    text(2,19,PSTR("Use as many dice as possible"));
    text(2,20,PSTR("End turn when you are happy"));
    text(2,22,PSTR("A / click / B: return"));
    do { input(); } while(!confirm() && !cancel());
}
static void credits(void) {
    banner(PSTR("Classic strategy for Uzebox"));
    text(4,9,PSTR("Original: Olivier Sangala"));
    text(4,12,PSTR("Uzebox port: Lee Weber"));
    text(4,15,PSTR("Menus, mouse and rules: 2026"));
    text(4,20,PSTR("A / click / B to go back"));
    do { input(); } while(!confirm() && !cancel());
}
static void title(void) {
    u8 row=0;
    for(;;) {
        banner(PSTR("Gamepad or SNES mouse"));
        text(5,8,PSTR("Local play")); text(5,10,PSTR("Online play")); text(5,12,PSTR("Options"));
        text(5,14,PSTR("How to play")); text(5,16,PSTR("About"));
        text(5,17,PSTR("Blue: dark")); text(21,17,computer[0] ? PSTR("CPU") : PSTR("Human"));
        text(5,18,PSTR("White: light")); text(21,18,computer[1] ? PSTR("CPU") : PSTR("Human"));
        text(3,20,PSTR("A or Start / left click"));
        s8 choice;
        do { choice=menuInput(&row,5,8); GetPrngNumber(0); } while(choice<0);
        if(choice==0) return;
        if(choice==1) { if(onlineMenu()) return; }
        else if(choice==2) options(); else if(choice==3) help(); else credits();
    }
}
static u8 pointForSlot(u8 slot) {
    u8 col=slot%14;
    if(col==12) return BG_BAR;
    if(col==13) return BG_OFF;
    return slot<14 ? 13+col : 12-col;
}
static u8 slotForPoint(u8 point) {
    if(point==BG_BAR) return game.turn ? 26 : 12;
    if(point==BG_OFF) return game.turn ? 13 : 27;
    return point>=13 ? point-13 : 26-point;
}
static u8 columnX(u8 col) {
    if(col==12) return 15;
    if(col==13) return 30;
    return col<6 ? 3+2*col : 17+2*(col-6);
}
static void mark(u8 slot,char c) { PrintChar(columnX(slot%14),slot<14 ? 12 : 14,c); }
static void block(u8 x,u8 y,const unsigned char *tiles,u8 offset) {
    for(u8 i=0;i<4;i++) SetTile(x+(i&1),y+(i>>1),pgm_read_byte(tiles+offset+i));
}
static void refresh(void) {
    gameGraphics=1; SetTileTable((const char *)game_tiles);
    DrawMap(0,1,(const char *)board_map);
    Fill(0,0,32,1,0); Fill(0,1,32,1,0); Fill(0,25,32,3,0);
    text(0,0,game.turn ? PSTR("WHITE") : PSTR("BLUE "));
    text(7,0,PSTR("Pips")); PrintInt(12,0,BG_Pips(&game,game.turn),false);
    text(16,0,PSTR("Score")); PrintInt(21,0,scores[0],false); PrintChar(26,0,':'); PrintInt(27,0,scores[1],false);
    for(u8 p=1;p<=24;p++) {
        u8 color=game.point[0][p] ? 0 : 1, count=game.point[color][p];
        u8 slot=slotForPoint(p), x=columnX(slot%14), top=slot<14;
        for(u8 i=0;i<count && i<5;i++) {
            u8 variant=((color*2+top)*12+slot%14)*5+i;
            block(x,top ? 2+2*i : 23-2*i,checker_tiles,pgm_read_byte(checker_lookup+variant));
        }
        if(count>5) PrintByte(x,top ? 10 : 16,count,false);
        /* Label quadrant ends; full-width two-digit labels on every narrow
           point run together at this resolution. The cursor readout below
           identifies every individual point. */
        if(p==1 || p==6 || p==7 || p==12 || p==13 || p==18 || p==19 || p==24)
            PrintByte(x,top ? 1 : 25,p,false);
    }
    text(15,3,PSTR("B")); PrintByte(15,4,game.point[0][BG_BAR],false);
    text(15,21,PSTR("W")); PrintByte(15,22,game.point[1][BG_BAR],false);
    text(29,3,PSTR("OFF")); PrintByte(30,5,game.point[1][BG_OFF],false);
    text(29,21,PSTR("OFF")); PrintByte(30,23,game.point[0][BG_OFF],false);
    if(phase!=ROLL) {
        block(0,11,dice_tiles,(game.dice[0]-1)*4);
        block(29,11,dice_tiles,(game.dice[1]-1)*4);
        PrintChar(0,13,preferredDie==0 ? '>' : ' '); PrintByte(1,13,game.remaining[0],false);
        PrintChar(29,13,preferredDie==1 ? '>' : ' '); PrintByte(30,13,game.remaining[1],false);
    }
    Fill(3,13,26,1,0);
    if(bgNet.enabled && netLocked()) text(3,13,PSTR("Contacting server..."));
    else if(bgNet.enabled && phase==NET_WAIT) text(3,13,PSTR("Waiting for opponent"));
    else if(bgNet.enabled && phase==NET_OFFER) text(3,13,PSTR("Waiting for cube reply"));
    else if(bgNet.enabled && phase==WON && bgNet.data[0]==5) text(3,13,PSTR("Opponent left the table"));
    else if(bgNet.enabled && phase==WON) text(3,13,(bgNet.data[7]&(1u<<bgNet.data[1])) ? PSTR("Waiting for rematch") : PSTR("A: rematch  B: menu"));
    else if(bgNet.enabled && game.turn!=bgNet.data[1] && phase!=WON) text(3,13,PSTR("Waiting for opponent"));
    else if(phase==ROLL) text(3,13,PSTR("A / left click: roll dice"));
    else if(phase==PASS) text(3,13,PSTR("No legal moves. A: pass"));
    else if(phase==WON) text(3,13,PSTR("A / click: play again"));
    else if(phase==COMMIT) text(3,13,PSTR("A: end turn  Y: undo"));
    else if(cpuTurn()) text(3,13,PSTR("Computer is moving..."));
    else if(notice) text(3,13,notice==1 ? PSTR("Pick a movable checker") : PSTR("Pick a legal destination"));
    else if(selected==255) text(3,13,game.point[game.turn][BG_BAR] ? PSTR("1. Select BAR to re-enter") : PSTR("1. Choose your checker"));
    else text(3,13,PSTR("2. Choose its destination"));
    for(u8 i=1;i<=4;i++) sprites[i].flags=SPRITE_OFF;
    if(phase==MOVE && (!bgNet.enabled || game.turn==bgNet.data[1])) {
        if(messages) {
            for(u8 i=0;i<moveCount;i++) {
                if(selected==255) mark(slotForPoint(moves[i].src),'*');
                else if(moves[i].src==selected) mark(slotForPoint(moves[i].dest),'*');
            }
        }
        if(selected!=255) {
            u8 slot=slotForPoint(selected);
            mark(slot,'+');
            if(selected!=BG_BAR && selected!=BG_OFF) {
                for(u8 i=1;i<=4;i++) sprites[i].flags=0;
                MoveSprite(1,columnX(slot%14)*8,slot<14 ? 16 : 184,2,2);
            }
        }
        PrintChar(columnX(cursor%14)+1,cursor<14 ? 12 : 14,'>');
    }
    if(phase==WON) {
        text(0,27,game.turn ? PSTR("White wins") : PSTR("Blue wins "));
        text(12,27,result==3 ? PSTR("BACKGAMMON!") : result==2 ? PSTR("GAMMON!") : PSTR("Single game"));
    } else {
        if(phase==ROLL) text(0,27,PSTR("X: double   Start: menu"));
        else if(cpuTurn()) text(0,27,PSTR("Please wait. Start: menu"));
        else if(phase==COMMIT || phase==PASS) text(0,27,hasMouse ? PSTR("Click End turn / Undo") : PSTR("A: end turn  Y: undo"));
        else if(hasMouse) text(0,27,selected==255 ? PSTR("Click: select  Right: menu") : PSTR("Click: move   Right: back"));
        else text(0,27,selected==255 ? PSTR("A: select  Start: menu") : PSTR("A: move  B: back  L/R: die"));
        if(cubeOwner<2) PrintChar(27,27,cubeOwner ? 'W' : 'B');
        PrintChar(28,27,'C'); PrintByte(29,27,cube,false);
        if(!cpuTurn() && (!bgNet.enabled || game.turn==bgNet.data[1])) {
            if(undoCount) text(0,26,PSTR("[Y Undo]"));
            if(phase==COMMIT || phase==PASS) text(22,26,PSTR("[End turn]"));
            if(phase==MOVE) {
                u8 point=pointForSlot(cursor);
                if(point==BG_BAR) text(9,26,PSTR("BAR"));
                else if(point==BG_OFF) text(9,26,PSTR("OFF"));
                else { text(9,26,PSTR("Point")); PrintByte(15,26,point,false); }
            }
        }
    }
    if(bgNet.enabled && (phase!=MOVE || game.turn!=bgNet.data[1]))
        text(10,26,bgNet.data[1] ? PSTR("You: White") : PSTR("You: Blue"));
}
static void updateMoves(void) {
    selected=255; notice=0; moveCount=BG_LegalMoves(&game,moves);
    phase=moveCount ? MOVE : PASS;
    if(moveCount) { cursor=slotForPoint(moves[0].src); preferredDie=moves[0].die; }
    aiTimer=0;
}
static void applyOnline(void) {
    const u8 *p=bgNet.data;
    bgNet.ready=0;
    if(!bgNet.joined) return;
    u16 revision=p[9]|((u16)p[10]<<8);
    if(!onlineForce && bgNet.replyCommand==NET_STATE && revision==onlineRevision) return;
    u8 previous=game.turn, previousPhase=phase;
    memcpy(game.point,p+19,52); game.turn=p[2];
    game.dice[0]=p[11]; game.dice[1]=p[12]; game.remaining[0]=p[13]; game.remaining[1]=p[14];
    cube=p[5]; cubeOwner=p[6]; result=p[4];
    scores[0]=p[15]|((u16)p[16]<<8); scores[1]=p[17]|((u16)p[18]<<8);
    undoCount=0; selected=255; notice=0; onlineRevision=revision; onlineForce=0;
    if(p[0]==0) phase=NET_WAIT;
    else if(p[0]==1) phase=ROLL;
    else if(p[0]==2) updateMoves();
    else if(p[0]==3) phase=NET_OFFER;
    else phase=WON;
    if(phase==WON && previousPhase!=WON) sound(FX_WIN);
    else if(previous!=game.turn && game.turn==p[1]) sound(FX_TURN);
    refresh();
}
static void onlineQuit(void) {
    banner(PSTR("Leaving online table"));
    for(u16 i=0;i<370 && (bgNet.busy || bgNet.queued);i++) input();
    bgNet.busy=bgNet.queued=bgNet.error=0;
    if(bgNet.joined && BGNet_Request(NET_LEAVE,0,0))
        for(u16 i=0;i<370 && (bgNet.busy || bgNet.queued);i++) input();
    bgNet.enabled=bgNet.joined=bgNet.ready=0; onlineRevision=0xffff; undoCount=0;
    scores[0]=localScores[0]; scores[1]=localScores[1];
}
static u8 onlineMenu(void) {
    localScores[0]=scores[0]; localScores[1]=scores[1];
    bgNet.enabled=bgNet.joined=bgNet.ready=0;
    for(;;) {
        banner(PSTR("Online Backgammon"));
        text(4,8,PSTR("Table:   <    >")); PrintByte(15,8,bgNet.table+1,false);
        text(4,10,PSTR("Local seat: <   >")); PrintByte(18,10,bgNet.seat+1,false);
        text(4,13,PSTR("Left/right: table")); text(4,14,PSTR("Up/down: local seat"));
        text(4,16,PSTR("[ Connect / Join ]")); text(3,18,PSTR("Tables 1-8: two players"));
        text(3,19,PSTR("9-16: practice computer")); text(3,22,PSTR("A: connect  B: return"));
        input();
        if(cancel()) return 0;
        if(pressed&BTN_LEFT) bgNet.table=(bgNet.table+15)%16;
        if(pressed&BTN_RIGHT) bgNet.table=(bgNet.table+1)%16;
        if(pressed&BTN_UP) bgNet.seat=(bgNet.seat+1)%4;
        if(pressed&BTN_DOWN) bgNet.seat=(bgNet.seat+3)%4;
        if(mousePressed&1) {
            if(mouseY>=64 && mouseY<80) bgNet.table=(bgNet.table+(mouseX<120 ? 15 : 1))%16;
            if(mouseY>=80 && mouseY<96) bgNet.seat=(bgNet.seat+(mouseX<144 ? 3 : 1))%4;
        }
        if((pressed&(BTN_A|BTN_START)) || ((mousePressed&1) && mouseY>=128 && mouseY<144)) {
            banner(PSTR("Checking saved UzeNet link"));
            if(BGNet_Connect()) {
                onlineRevision=0xffff; onlineForce=1;
                BGNet_Request(NET_STATE,0,0);
                banner(PSTR("Joining online table"));
                do { input(); if(cancel()) { onlineQuit(); return 0; } }
                while(!bgNet.joined && !bgNet.error);
                if(bgNet.joined) return 1;
            }
            bgNet.enabled=0;
            banner(PSTR("Could not join online table"));
            text(3,9,PSTR("Check saved link in UNTool")); text(3,12,PSTR("Table may be full or closed"));
            text(3,14,PSTR("Error code: ")); PrintByte(15,14,bgNet.error,false);
            text(3,16,PSTR("A / click: retry")); text(3,18,PSTR("B / right click: return"));
            do { input(); } while(!confirm() && !cancel());
            if(cancel()) return 0;
        }
    }
}
static u8 randomDie(void) { return 1+GetPrngNumber(0)%6; }
static void newGame(void) {
    if(bgNet.enabled) { onlineForce=1; applyOnline(); return; }
    BG_NewGame(&game); cube=1; cubeOwner=2; result=0; undoCount=0;
    u8 a,b; do { a=randomDie(); b=randomDie(); } while(a==b);
    game.turn=b>a;
    BG_SetDice(&game,a,b); updateMoves(); sound(FX_ROLL); refresh();
}
static void endTurn(void) {
    undoCount=0;
    game.turn^=1; selected=255; notice=0; phase=ROLL; aiTimer=0;
    game.remaining[0]=game.remaining[1]=0;
    if(!cpuTurn()) sound(FX_TURN);
}
static void win(u8 multiplier) {
    result=multiplier; phase=WON; selected=255;
    scores[game.turn]+=(u16)cube*multiplier;
    undoCount=0; sound(FX_WIN);
}
static void commitTurn(void) {
    if(bgNet.enabled) { if(!BGNet_Request(NET_TURN,undoCount,onlineMoves)) sound(FX_INVALID); refresh(); return; }
    u8 won=BG_Result(&game);
    if(won) win(won); else endTurn();
    refresh();
}
static u8 undoMove(void) {
    if(!undoCount || cpuTurn() || phase==WON || phase==ROLL || (bgNet.enabled && netLocked())) { sound(FX_INVALID); return 0; }
    game=undoStates[--undoCount]; updateMoves(); sound(FX_SELECT); refresh(); return 1;
}
static void piecePosition(u8 point,u8 stack,u8 *x,u8 *y) {
    u8 slot=slotForPoint(point);
    *x=columnX(slot%14);
    if(point==BG_BAR) *y=game.turn ? 19 : 4;
    else if(point==BG_OFF) *y=game.turn ? 4 : 22;
    else *y=slot<14 ? 2+2*stack : 23-2*stack;
}
static void animateMove(BGMove m,const BGState *before) {
    if(cpuTurn() && !slowAI) return;
    u8 sx,sy,dx,dy;
    u8 sourceCount=before->point[game.turn][m.src], destCount=before->point[game.turn][m.dest];
    piecePosition(m.src,sourceCount>5 ? 4 : sourceCount-1,&sx,&sy);
    piecePosition(m.dest,destCount>4 ? 4 : destCount,&dx,&dy);
    refresh();
    /* Hide the arriving checker until its sprite reaches the destination.
       Coordinates stay tile-aligned, using four sprite RAM tiles at most. */
    if(m.dest!=BG_BAR && m.dest!=BG_OFF && destCount<5) {
        for(u8 i=0;i<4;i++) SetTile(dx+(i&1),dy+(i>>1),pgm_read_byte(board_map+2+(dy-1+(i>>1))*32+dx+(i&1)));
    }
    for(u8 i=1;i<=4;i++) sprites[i].flags=SPRITE_OFF;
    MapSprite(5,flight_maps[game.turn]);
    for(u8 frame=0;frame<=6;frame++) {
        s16 x=sx+((s16)dx-sx)*frame/6, y=sy+((s16)dy-sy)*frame/6;
        MoveSprite(5,x*8,y*8,2,2);
        for(u8 i=5;i<=8;i++) sprites[i].flags=0;
        input(); input();
    }
    for(u8 i=5;i<=8;i++) sprites[i].flags=SPRITE_OFF;
}
static void playMove(BGMove m) {
    BGState before=game;
    if(!BG_Play(&game,m)) return;
    if(!cpuTurn() && undoCount<4) {
        if(bgNet.enabled) { onlineMoves[undoCount*3]=m.src; onlineMoves[undoCount*3+1]=m.dest; onlineMoves[undoCount*3+2]=m.die; }
        undoStates[undoCount++]=before;
    }
    sound(m.hit ? FX_HIT : FX_MOVE);
    animateMove(m,&before);
    u8 won=BG_Result(&game);
    if(won || (!game.remaining[0] && !game.remaining[1])) {
        selected=255;
        if(cpuTurn()) { if(won) win(won); else endTurn(); }
        else phase=COMMIT;
    }
    else updateMoves();
    refresh();
}
static void activate(void) {
    u8 point=pointForSlot(cursor);
    notice=0;
    if(selected==255) {
        for(u8 i=0;i<moveCount;i++) if(moves[i].src==point) { selected=point; sound(FX_SELECT); return; }
        notice=1; sound(FX_INVALID);
        return;
    }
    if(point==selected) { selected=255; return; }
    s8 found=-1;
    for(u8 i=0;i<moveCount;i++) if(moves[i].src==selected && moves[i].dest==point) {
        found=i; if(moves[i].die==preferredDie) break;
    }
    if(found>=0) playMove(moves[found]);
    else {
        for(u8 i=0;i<moveCount;i++) if(moves[i].src==point) { selected=point; sound(FX_SELECT); return; }
        notice=2; sound(FX_INVALID);
    }
}
static u8 mouseBoard(void) {
    u8 x=mouseX/8, row=mouseY/8, col;
    if(!row) return 0;
    u8 y=row-1;
    if(y<1 || y>23 || (y>10 && y<14) || x<3) return 0;
    if(x>=29) col=13;
    else if(x>=15 && x<=16) col=12;
    else col=x<15 ? (x-3)/2 : 6+(x-17)/2;
    cursor=col+(y>=14 ? 14 : 0); return 1;
}
static s8 pauseMenu(void) {
    u8 row=0;
    for(;;) {
        if(bgNet.enabled) {
            banner(PSTR("Online game paused"));
            text(5,8,PSTR("Resume")); text(5,10,PSTR("Undo last move")); text(5,12,PSTR("Refresh server state"));
            text(5,14,PSTR("How to play")); text(5,16,PSTR("Leave table"));
            s8 pick; do { pick=menuInput(&row,5,8); } while(pick==-1);
            if(pick==-2 || pick==0) return 0;
            if(pick==1) { undoMove(); return 0; }
            if(pick==2) { onlineForce=1; BGNet_Request(NET_STATE,0,0); return 0; }
            if(pick==3) { help(); continue; }
            onlineQuit(); return 4;
        }
        banner(PSTR("Game paused"));
        text(5,8,PSTR("Resume")); text(5,10,undoCount ? PSTR("Undo last move") : PSTR("Undo (not available)"));
        text(5,12,PSTR("New game")); text(5,14,PSTR("Options")); text(5,16,PSTR("How to play")); text(5,18,PSTR("Quit to title"));
        s8 choice; do { choice=menuInput(&row,6,8); } while(choice==-1);
        if(choice==-2 || choice==0) return 0;
        if(choice==1) { undoMove(); return 0; }
        if(choice==2) return 1;
        if(choice==5) return 4;
        if(choice==3) options(); else help();
    }
}
static void offerDouble(void) {
    if(bgNet.enabled) {
        if(phase!=ROLL || cube>=64 || (cubeOwner!=2 && cubeOwner!=game.turn) || !BGNet_Request(NET_DOUBLE,0,0)) sound(FX_INVALID);
        refresh(); return;
    }
    if(phase!=ROLL || cube>=64 || (cubeOwner!=2 && cubeOwner!=game.turn)) return;
    u8 opponent=game.turn^1, accepted;
    if(computer[opponent]) accepted=BG_Pips(&game,opponent)<BG_Pips(&game,game.turn)+35;
    else {
        banner(opponent ? PSTR("White: Blue offers a double") : PSTR("Blue: White offers a double"));
        text(5,8,PSTR("Accept double")); text(5,10,PSTR("Drop - concede game"));
        u8 row=0; s8 choice; do { choice=menuInput(&row,2,8); } while(choice<0);
        accepted=choice==0;
    }
    if(accepted) { cube*=2; cubeOwner=opponent; }
    else win(1);
    refresh();
}
static BGMove computerMove(void) {
    s16 best=-32767; u8 index=0;
    for(u8 i=0;i<moveCount;i++) {
        BGMove m=moves[i];
        s16 value=game.dice[m.die]+(GetPrngNumber(0)&3);
        if(m.dest==BG_OFF) value+=100;
        if(m.src==BG_BAR) value+=40;
        if(m.hit) value+=25;
        if(m.dest && game.point[game.turn][m.dest]==1) value+=18;
        if(m.src!=BG_BAR && game.point[game.turn][m.src]==2) value-=12;
        if(value>best) { best=value; index=i; }
    }
    return moves[index];
}
int main(void) {
    UZENET_ROM_IDENTITY_KEEP(releaseIdentity);
    SetTileTable((const char *)font_tiles); SetFontTilesIndex(0);
    InitMusicPlayer(audioPatches); SetMasterVolume(150);
    SetSpritesTileTable((const char *)sprite_tiles);
    ClearVram(); GetPrngNumber(0xace1);
    MapSprite(0,pointer_map); sprites[0].flags=SPRITE_OFF;
    MapSprite(1,selection_map);
    for(u8 i=1;i<=8;i++) sprites[i].flags=SPRITE_OFF;
    WaitVsync(8);
    for(;;) {
        title(); newGame();
        for(;;) {
            input();
            if(bgNet.enabled && bgNet.ready) applyOnline();
            if(bgNet.enabled && bgNet.error) {
                banner(PSTR("Network needs refresh"));
                text(3,9,PSTR("A / click: reconnect")); text(3,12,PSTR("B / right click: leave"));
                text(3,14,PSTR("Error code: ")); PrintByte(15,14,bgNet.error,false);
                text(3,16,PSTR("Refresh checks server state")); text(3,18,PSTR("No moves are sent twice"));
                while(!confirm() && !cancel()) input();
                if(cancel()) { onlineQuit(); break; }
                banner(PSTR("Checking saved UzeNet link"));
                if(BGNet_Connect()) { onlineForce=1; BGNet_Request(NET_STATE,0,0); }
                refresh(); continue;
            }
            if((pressed&BTN_START) || ((mousePressed&2) && selected==255) || (bgNet.enabled && phase==WON && (pressed&BTN_B))) {
                s8 action=pauseMenu();
                if(action==4) break;
                if(action==1) newGame(); else refresh();
                continue;
            }
            if(bgNet.enabled && netLocked()) continue;
            if(phase==WON) {
                if(confirm()) {
                    if(!bgNet.enabled) newGame();
                    else if(bgNet.data[0]==5) { onlineQuit(); break; }
                    else if(!(bgNet.data[7]&(1u<<bgNet.data[1]))) { BGNet_Request(NET_REMATCH,0,0); refresh(); }
                }
                continue;
            }
            if(bgNet.enabled && phase==NET_OFFER && game.turn!=bgNet.data[1]) {
                u8 row=0; banner(PSTR("Opponent offers a double"));
                text(5,8,PSTR("Accept double")); text(5,10,PSTR("Drop - concede game"));
                s8 pick; do { pick=menuInput(&row,2,8); } while(pick==-1);
                if(pick==-2) { if(pauseMenu()==4) break; refresh(); continue; }
                BGNet_Request(pick ? NET_DROP : NET_ACCEPT,0,0); refresh(); continue;
            }
            if(bgNet.enabled && (phase==NET_WAIT || phase==NET_OFFER || game.turn!=bgNet.data[1])) continue;
            if(!cpuTurn() && ((pressed&BTN_Y) || (undoCount && (mousePressed&1) && mouseY>=208 && mouseY<216 && mouseX<64))) { undoMove(); continue; }
            if(cpuTurn()) {
                if(++aiTimer >= (slowAI ? 40 : 3)) {
                    aiTimer=0;
                    if(phase==ROLL) { sound(FX_ROLL); BG_SetDice(&game,randomDie(),randomDie()); updateMoves(); refresh(); }
                    else if(phase==PASS || phase==COMMIT) commitTurn();
                    else playMove(computerMove());
                }
                continue;
            }
            if(phase==ROLL) {
                if(pressed&BTN_X) offerDouble();
                else if((pressed&BTN_A) || (mousePressed&1)) {
                    sound(FX_ROLL);
                    if(bgNet.enabled) BGNet_Request(NET_ROLL,0,0);
                    else { BG_SetDice(&game,randomDie(),randomDie()); updateMoves(); }
                    refresh();
                }
                continue;
            }
            if(phase==PASS || phase==COMMIT) {
                if((pressed&(BTN_A|BTN_SELECT)) || ((mousePressed&1) && mouseX>=176 && mouseY>=208 && mouseY<216)) commitTurn();
                continue;
            }
            u8 dirty=0, col=cursor%14, row=cursor/14;
            if(pressed&BTN_LEFT) { cursor=row*14+(col+13)%14; dirty=1; }
            if(pressed&BTN_RIGHT) { cursor=row*14+(col+1)%14; dirty=1; }
            if(pressed&(BTN_UP|BTN_DOWN)) { cursor=(cursor+14)%28; dirty=1; }
            if((mouseMoved || (mousePressed&1)) && hasMouse && mouseBoard()) dirty=1;
            if(pressed&(BTN_SL|BTN_SR)) { preferredDie^=1; dirty=1; }
            if(cancel()) { selected=255; notice=0; dirty=1; }
            if(mousePressed&1 && mouseY>=88 && mouseY<112 && (mouseX<16 || mouseX>=232)) {
                preferredDie=mouseX>=232; dirty=1;
            } else if((pressed&BTN_A) || ((mousePressed&1) && mouseBoard())) { activate(); dirty=1; }
            if(dirty) refresh();
        }
    }
}
