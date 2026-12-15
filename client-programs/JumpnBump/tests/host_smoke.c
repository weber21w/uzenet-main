#define JNB_HOST_TEST 1
#include "../JumpnBump.c"
#include <stdio.h>
#include <string.h>

SpriteStruct sprites[MAX_SPRITES];
static u8 vram[SCREEN_TILES_V][SCREEN_TILES_H];
static u8 oob_write;
static u8 bad_tile;
static u16 joypads[MAX_PLAYERS];

void SetTile(u8 x,u8 y,unsigned int tile){
    if(x >= SCREEN_TILES_H || y >= SCREEN_TILES_V){ oob_write = 1u; return; }
    if(tile >= JNB_BG_TILE_COUNT) bad_tile = 1u;
    vram[y][x] = (u8)tile;
}
void ClearVram(void){ memset(vram,0,sizeof(vram)); }
void SetTileTable(const char *table){ (void)table; }
void SetSpritesTileBank(u8 bank,const char *table){ (void)bank; (void)table; }
void InitMusicPlayer(const void *patches){ (void)patches; }
void SetMasterVolume(u8 volume){ (void)volume; }
void TriggerFx(u8 patch,u8 volume,bool retrig){ (void)patch; (void)volume; (void)retrig; }
u16 ReadJoypad(u8 port){ return port < MAX_PLAYERS ? joypads[port] : 0u; }
void WaitVsync(u8 frames){ (void)frames; }

static int require(int condition, int code, const char *message){
    if(condition) return 0;
    fprintf(stderr,"FAIL %d: %s\n",code,message);
    return code;
}

int main(void){
    int rc;
    if((rc=require(JNB_BG_MAP_CELLS == 1408u && JNB_BG_PLAYFIELD_TILE_COUNT == 192u,1,"background map dimensions"))) return rc;
    for(u16 i=0;i<JNB_BG_MAP_CELLS;++i)
        if((rc=require(pgm_read_byte(&jnb_bg_map[i]) < JNB_BG_TILE_COUNT,2,"background map index"))) return rc;
    if((rc=require(SPRITE_DATA_SIZE == 198u,3,"sprite tile count"))) return rc;
    if((rc=require(JNB_PLAYER_SPRITE_TILE_COUNT == 144u,4,"player frame span"))) return rc;

    {
        /* Collision map is the released data/levelmap.txt plus a solid row. */
        static const char *const lv[16] = {
            "1110000000000000000000","1000000000001000011000","1000111100001100000000",
            "1000000000011110000011","1100000000111000000001","1110001111110000000001",
            "1000000000000011110001","1000000000000000000011","1110011100000000000111",
            "1000000000003100000001","1000000000031110000001","1011110000311111111001",
            "1000000000000000000001","1100000000000000000011","2222222214000001333111",
            "1111111111111111111111"};
        for(u8 r=0;r<MAP_H;++r) for(u8 c=0;c<MAP_W;++c){
            const u8 want = r < 16u ? (u8)(lv[r][c]-'0') : BAN_SOLID;
            if((rc=require(JnbBanAtCell(r,c)==want,37,"levelmap.txt collision map"))) return rc;
        }
    }

    JnbInitGame();
    for(u8 i=0;i<MAX_PLAYERS;++i){
        s16 x=(s16)(player[i].x>>JNB_FP_SHIFT), y=(s16)(player[i].y>>JNB_FP_SHIFT);
        if((rc=require(JnbBanAtPixel((s16)(x+8),(s16)(y+8)) == BAN_VOID,5,"spawn in void"))) return rc;
        if((rc=require(blocking(JnbBanAtPixel((s16)(x+8),(s16)(y+16))),6,"spawn has ground"))) return rc;
    }

    JnbRenderGame();
    if((rc=require(!oob_write,7,"renderer VRAM bounds"))) return rc;
    if((rc=require(!bad_tile,8,"renderer tile budget"))) return rc;

    s16 bot_start[3] = {player[1].x,player[2].x,player[3].x};
    for(unsigned frame=0;frame<360;++frame){
        JnbStepGame();
        JnbRenderGame();
        if((rc=require(!oob_write,9,"runtime renderer VRAM bounds"))) return rc;
        for(u8 i=0;i<MAX_PLAYERS;++i){
            if((rc=require(player[i].x >= 0 && player[i].x <= (s16)((JNB_WORLD_W-JNB_PLAYER_W)<<JNB_FP_SHIFT),10,"player horizontal bounds"))) return rc;
        }
    }
    if((rc=require(player[1].x != bot_start[0] || player[2].x != bot_start[1] || player[3].x != bot_start[2],11,"bots moved"))) return rc;

    player_enabled = 0x03u;
    bot_enabled = 0u;
    teams = 0x04u; /* P0 team 0, P1 team 1. */
    memset(&player[0],0,sizeof(player[0]));
    memset(&player[1],0,sizeof(player[1]));
    player[0].x = (s16)(100 << JNB_FP_SHIFT);
    player[0].y = (s16)(82 << JNB_FP_SHIFT);
    player[0].y_add = 90;
    player[1].x = (s16)(100 << JNB_FP_SHIFT);
    player[1].y = (s16)(92 << JNB_FP_SHIFT);
    player_collisions();
    if((rc=require((player[1].state & STATE_DEAD) != 0u,12,"stomp kills victim"))) return rc;
    if((rc=require(player[0].bumps == 1u && player[0].bumped[1] == 1u,13,"stomp score bookkeeping"))) return rc;
    if((rc=require(player[0].y_add == STOMP_BOUNCE,14,"stomp bounce"))) return rc;

    for(u8 i=0;i<MAX_PLAYERS;++i){
        player[i].state = 0u;
        player[i].x_add = 0;
        player[i].y_add = 0;
        u8 f = JnbPlayerImage(&player[i]);
        u16 last_tile = (u16)((i*JNB_PLAYER_FRAMES_PER_COLOR+f)*4u+3u);
        if((rc=require(last_tile < SPRITE_DATA_SIZE,15,"player frame inside sprite bank"))) return rc;
    }

    /* Standing gravity should be absorbed by the same floor probe every frame;
       grounded state must not flicker because of fractional fixed-point motion. */
    memset(&player[0],0,sizeof(player[0]));
    player_enabled = 0x01u;
    player[0].x = (s16)(128 << JNB_FP_SHIFT);
    player[0].y = (s16)(208 << JNB_FP_SHIFT); /* floor begins at y=224 */
    player[0].state = STATE_GROUNDED;
    for(u8 i=0;i<16u;++i){
        player[0].pad = player[0].last_pad = 0u;
        step_player(0u);
        if((rc=require((player[0].state & STATE_GROUNDED) != 0u,16,"grounded state stable"))) return rc;
        if((rc=require((player[0].y >> JNB_FP_SHIFT) == 208,17,"standing player does not sink"))) return rc;
    }

    /* Bot should evade a falling opponent instead of running under a stomp. */
    player_enabled = 0x03u;
    bot_enabled = 0x02u;
    teams = 0x04u;
    memset(&player[0],0,sizeof(player[0]));
    memset(&player[1],0,sizeof(player[1]));
    player[0].x = (s16)(116 << JNB_FP_SHIFT);
    player[0].y = (s16)(80 << JNB_FP_SHIFT);
    player[0].y_add = 40;
    player[1].x = (s16)(100 << JNB_FP_SHIFT);
    player[1].y = (s16)(100 << JNB_FP_SHIFT);
    player[1].state = STATE_GROUNDED;
    bot_hold[1] = bot_roam[1] = 0u; bot_dist[1] = 0xffu;
    bot_input(1u);
    if((rc=require((player[1].pad & BTN_LEFT) != 0u && (player[1].pad & BTN_RIGHT) == 0u,18,"bot stomp evasion"))) return rc;

    /* On level ground, a nearby opponent should provoke an offensive hop;
       this restores aggression without the old random-jump behavior. */
    memset(&player[0],0,sizeof(player[0]));
    memset(&player[1],0,sizeof(player[1]));
    player[0].x = (s16)(158 << JNB_FP_SHIFT);
    player[0].y = (s16)(208 << JNB_FP_SHIFT);
    player[0].state = STATE_GROUNDED;
    player[1].x = (s16)(128 << JNB_FP_SHIFT);
    player[1].y = (s16)(208 << JNB_FP_SHIFT);
    player[1].state = STATE_GROUNDED;
    bot_hold[1] = bot_roam[1] = 0u; bot_dist[1] = 0xffu;
    bot_input(1u);
    if((rc=require((player[1].pad & (BTN_RIGHT|BTN_UP)) == (BTN_RIGHT|BTN_UP),19,"bot offensive hop"))) return rc;

    /* Pass 04 briefly applied right acceleration twice. Keep left/right run
       acceleration symmetric. */
    memset(&player[0],0,sizeof(player[0]));
    player[0].x = (s16)(128 << JNB_FP_SHIFT);
    player[0].y = (s16)(208 << JNB_FP_SHIFT);
    player[0].state = STATE_GROUNDED;
    player[0].pad = BTN_LEFT;
    step_player(0u);
    { s16 left_speed = player[0].x_add;
      memset(&player[0],0,sizeof(player[0]));
      player[0].x = (s16)(128 << JNB_FP_SHIFT);
      player[0].y = (s16)(208 << JNB_FP_SHIFT);
      player[0].state = STATE_GROUNDED;
      player[0].pad = BTN_RIGHT;
      step_player(0u);
      if((rc=require(left_speed == -X_ACCEL_RUN && player[0].x_add == X_ACCEL_RUN,20,"left/right acceleration symmetric"))) return rc;
    }


    /* BTN_B and Up share press/hold/release jump physics. */
    {
        player_t up[24],b[24];
        for(u8 pass=0;pass<2;pass++){
            memset(&player[0],0,sizeof player[0]);
            player[0].x=128<<JNB_FP_SHIFT;player[0].y=208<<JNB_FP_SHIFT;
            player[0].state=STATE_GROUNDED|STATE_JUMP_READY;
            for(u8 f=0;f<24;f++){
                player[0].pad=f<8?(pass?BTN_B:BTN_UP):0;
                step_player(0);(pass?b:up)[f]=player[0];
            }
        }
        for(u8 f=0;f<24;f++){
            if((rc=require(up[f].y==b[f].y && up[f].y_add==b[f].y_add && up[f].state==b[f].state,50,"BTN_B jump/hold/release matches Up")))return rc;
        }
    }
    /* ---- Pass 22 original-physics parity -------------------------------- */
    player_enabled = 0x01u;
    bot_enabled = 0u;
    /* Variable jump height: releasing Up cuts the rise (jump_abort). */
    {
        s16 peak_hold = 0, peak_tap = 0;
        for(u8 mode=0; mode<2; ++mode){
            memset(&player[0],0,sizeof(player[0]));
            player[0].x = (s16)(128 << JNB_FP_SHIFT);
            player[0].y = (s16)(208 << JNB_FP_SHIFT);
            player[0].state = STATE_GROUNDED | STATE_JUMP_READY;
            s16 top = player[0].y;
            for(u8 f=0; f<60; ++f){
                player[0].pad = (mode == 0 || f < 3) ? BTN_UP : 0u;
                step_player(0u);
                if(player[0].y < top) top = player[0].y;
            }
            if(mode == 0) peak_hold = top; else peak_tap = top;
        }
        if((rc=require(peak_tap - peak_hold > (16 << JNB_FP_SHIFT),21,"tap jump much lower than held jump"))) return rc;
    }
    /* Air keeps horizontal momentum; ground friction stops a rabbit. */
    memset(&player[0],0,sizeof(player[0]));
    player[0].x = (s16)(128 << JNB_FP_SHIFT);
    player[0].y = (s16)(100 << JNB_FP_SHIFT);
    player[0].x_add = 60;
    step_player(0u);
    if((rc=require(player[0].x_add == 60,22,"no air friction"))) return rc;
    memset(&player[0],0,sizeof(player[0]));
    player[0].x = (s16)(128 << JNB_FP_SHIFT);
    player[0].y = (s16)(208 << JNB_FP_SHIFT);
    player[0].x_add = 60;
    step_player(0u);
    if((rc=require(player[0].x_add == 60 - X_FRICTION,23,"ground friction"))) return rc;
    /* Turning around uses the stronger 16384 acceleration. */
    player[0].pad = BTN_LEFT;
    step_player(0u);
    if((rc=require(player[0].x_add == 60 - X_FRICTION - X_ACCEL_TURN,24,"turnaround acceleration"))) return rc;

    /* Side bump: rabbits never overlap; they end exactly 12 px apart and
       exchange (reflected) velocities. */
    player_enabled = 0x03u;
    teams = 0x04u;
    memset(&player[0],0,sizeof(player[0]));
    memset(&player[1],0,sizeof(player[1]));
    player[0].x = (s16)(120 << JNB_FP_SHIFT);
    player[0].y = (s16)(208 << JNB_FP_SHIFT);
    player[0].x_add = 80;
    player[1].x = (s16)(128 << JNB_FP_SHIFT);
    player[1].y = (s16)(208 << JNB_FP_SHIFT);
    player[1].x_add = -40;
    player_collisions();
    if((rc=require(player[1].x - player[0].x == COLLIDE_DIST,25,"bump separates 12 px"))) return rc;
    if((rc=require(player[0].x_add == -40 && player[1].x_add == 80,26,"bump swaps reflected velocity"))) return rc;
    if((rc=require(!(player[0].state & STATE_DEAD) && !(player[1].state & STATE_DEAD),27,"side bump is not a kill"))) return rc;
    /* Mid-air overlap regression: two rabbits flying into each other must not
       pass through.  Run the full step for a few frames. */
    memset(&player[0],0,sizeof(player[0]));
    memset(&player[1],0,sizeof(player[1]));
    player[0].x = (s16)(100 << JNB_FP_SHIFT); player[0].y = (s16)(100 << JNB_FP_SHIFT);
    player[1].x = (s16)(140 << JNB_FP_SHIFT); player[1].y = (s16)(100 << JNB_FP_SHIFT);
    player[0].x_add = X_SPEED_MAX; player[1].x_add = -X_SPEED_MAX;
    for(u8 f=0; f<30; ++f){
        step_player(0u); step_player(1u); player_collisions();
        if((rc=require(player[1].x - player[0].x >= COLLIDE_DIST - (2 << JNB_FP_SHIFT) || player[1].x < player[0].x - (32 << JNB_FP_SHIFT) ,28,"air bump never overlaps"))) return rc;
    }
    if((rc=require(player[0].x < player[1].x,29,"air bump: rabbits did not pass through"))) return rc;

    /* Head bonk: a rising rabbit under a rising rabbit loses its rise. */
    memset(&player[0],0,sizeof(player[0]));
    memset(&player[1],0,sizeof(player[1]));
    player[0].x = player[1].x = (s16)(100 << JNB_FP_SHIFT);
    player[0].y = (s16)(90 << JNB_FP_SHIFT); player[0].y_add = -100;
    player[1].y = (s16)(98 << JNB_FP_SHIFT); player[1].y_add = -200;
    player_collisions();
    if((rc=require(!(player[1].state & STATE_DEAD) && player[1].y_add == 0,30,"head bonk"))) return rc;

    /* Spring at levelmap (row 14, col 9) launches with -400000. */
    player_enabled = 0x01u;
    memset(&player[0],0,sizeof(player[0]));
    player[0].x = (s16)(144 << JNB_FP_SHIFT);
    player[0].y = (s16)(200 << JNB_FP_SHIFT);
    player[0].y_add = 100;
    for(u8 f=0; f<8 && player[0].y_add >= 0; ++f) step_player(0u);
    if((rc=require(player[0].y_add == JUMP_SPRING + GRAVITY_NORMAL || player[0].y_add == JUMP_SPRING,31,"spring launch"))) return rc;
    if((rc=require(jnb_spring_frame == 0u,32,"spring animation triggered"))) return rc;

    /* Lonely bot roams instead of idling. */
    player_enabled = 0x03u;
    bot_enabled = 0x02u;
    JnbInitGame();
    player_enabled = 0x02u; /* nobody to chase */
    bot_enabled = 0x02u;
    {
        s16 x0 = player[1].x, xmin = x0, xmax = x0;
        for(u16 f=0; f<240; ++f){
            collect_input();
            step_player(1u);
            if(player[1].x < xmin) xmin = player[1].x;
            if(player[1].x > xmax) xmax = player[1].x;
        }
        if((rc=require(xmax - xmin > (24 << JNB_FP_SHIFT),33,"bot roams when alone"))) return rc;
    }

    /* Bots do not re-decide every frame (reaction window). */
    {
        player_enabled = 0x03u; bot_enabled = 0x02u;
        bot_hold[1] = 0u;
        bot_input(1u);
        if((rc=require(bot_hold[1] >= 4u && bot_hold[1] <= 11u,34,"bot reaction window"))) return rc;
    }

    /* Stomp spawns gibs within the budget. */
    {
        u8 n = 0;
        for(u8 i=0;i<JNB_MAX_GIBS;++i) jnb_gibs[i].frame = 0xffu;
        player_enabled = 0x03u;
        memset(&player[0],0,sizeof(player[0]));
        memset(&player[1],0,sizeof(player[1]));
        player[0].x = player[1].x = (s16)(100 << JNB_FP_SHIFT);
        player[0].y = (s16)(82 << JNB_FP_SHIFT); player[0].y_add = 40;
        player[1].y = (s16)(92 << JNB_FP_SHIFT);
        player_collisions();
        for(u8 i=0;i<JNB_MAX_GIBS;++i) if(jnb_gibs[i].frame != 0xffu) ++n;
        if((rc=require(n >= 3u && n <= JNB_MAX_GIBS,35,"gib burst"))) return rc;
        for(u16 f=0; f<400; ++f){ update_gibs(); ++jnb_frame_counter; }
        n = 0;
        for(u8 i=0;i<JNB_MAX_GIBS;++i) if(jnb_gibs[i].frame != 0xffu) ++n;
        if((rc=require(n == 0u,36,"gibs expire"))) return rc;
    }
    /* Respawn protection reuses the dead/alive countdown byte. */
    {
        player_enabled=3;bot_enabled=0;
        memset(player,0,sizeof player);player[0].y_add=40;
        kill_player(0,1);
        for(u8 i=0;i<RESPAWN_FRAMES;i++)step_player(1);
        if((rc=require(!(player[1].state&STATE_DEAD) && (player[1].state&STATE_INVINCIBLE) && player[1].respawn_timer==INVINCIBLE_FRAMES,60,"respawn starts full protection")))return rc;
        unsigned hidden=0;for(u8 i=0;i<16;i++)hidden+=!!respawn_blink_hidden(&player[1],i);
        if((rc=require(hidden==8,61,"protection blinks two fields on/two off")))return rc;
        player[0].y_add=40;kill_player(0,1);
        if((rc=require(!(player[1].state&STATE_DEAD) && player[0].bumps==1 && player[0].y_add==STOMP_BOUNCE,62,"protected victim survives, no score, stomper bounces")))return rc;
        for(u8 i=0;i<INVINCIBLE_FRAMES-1;i++)step_player(1);
        if((rc=require(player[1].respawn_timer==1 && (player[1].state&STATE_INVINCIBLE),63,"protection lasts full countdown")))return rc;
        step_player(1);
        if((rc=require(!player[1].respawn_timer && !(player[1].state&STATE_INVINCIBLE),64,"protection expires")))return rc;
        player[0].y_add=40;kill_player(0,1);
        if((rc=require((player[1].state&STATE_DEAD) && player[0].bumps==2,65,"normal stomps resume after expiry")))return rc;
    }
    puts("JumpnBump pass 22 host smoke tests: PASS");
    return 0;
}
