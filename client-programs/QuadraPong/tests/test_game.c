#include <assert.h>
#include <stdio.h>
#define main game_main
#include "../QuadraPong.c"
#undef main
/* No transport is needed for deterministic gameplay/snapshot fixtures. */
void Uzenet_Init(void){}void Uzenet_Begin(uint8_t n){(void)n;}void Uzenet_Poll(void){}
void Uzenet_Play(void){}void Uzenet_Finish(void){}
uint8_t Uzenet_Phase(void){return QN_FAILED;}uint8_t Uzenet_Error(void){return 0;}
uint8_t Uzenet_LocalMask(void){return 1;}uint32_t Uzenet_Seed(void){return 1;}
u8 *Uzenet_Workspace(void){static u8 buffer[25];return buffer;}
void Uzenet_TxWrite(uint8_t off,const void*p,uint8_t n){(void)off;(void)p;(void)n;}
void Uzenet_RxRead(uint8_t off,void*p,uint8_t n){(void)off;(void)p;(void)n;}
void Uzenet_Close(void){}
static void begin(void){for(u8 p=0;p<4;p++)players[p].type=TYPE_HUMAN;lives=11;BeginGame(0x12345678);}
static uint32_t hash(void){uint32_t h=2166136261u;for(size_t i=0;i<sizeof game;i++)h=(h^((u8*)&game)[i])*16777619u;return h;}
static void equal_goals_and_corner_scores(void){
    begin();assert(P12_MAX_Y-P12_MIN_Y==80 && P34_MAX_X-P34_MIN_X==80);
    for(u8 p=0;p<4;p++){
        unsigned open=0,visible=0;
        for(u16 at=0;at<(p<2?192:256);at++){
            u8 x=p<2?(p?248:0):at,y=p<2?at:p==2?0:184;
            open+=!SolidPixel(x,y);visible+=vram[(y/8)*32+x/8]==RAM_TILES_COUNT;
        }
        assert(open==QP_GOAL_SPAN && visible==QP_GOAL_SPAN);
        players[p].type=0;PrepareField();
        for(u16 at=p<2?P12_MIN_Y:P34_MIN_X;at<(p<2?QP_GOAL_Y_END:QP_GOAL_X_END);at++)
            assert(SolidPixel(p<2?(p?248:0):at,p<2?at:p==2?0:184));
        players[p].type=TYPE_HUMAN;PrepareField();
    }
    const u8 xs[4]={2,28,28,2},ys[4]={0,22,0,22},bank[4]={105,125,165,145},color[4]={7,56,192,55};
    for(u8 p=0;p<4;p++){
        assert(SolidPixel(xs[p]*8,ys[p]*8));
        assert(vram[ys[p]*32+xs[p]]==RAM_TILES_COUNT+bank[p]+1);
        assert(vram[(ys[p]+1)*32+xs[p]]==RAM_TILES_COUNT+bank[p]+11);
        for(u8 tile=0;tile<20;tile++)for(u8 at=0;at<64;at++){
            u8 pixel=pgm_read_byte(tile_data+(bank[p]+tile)*64+at);
            u8 grid=pgm_read_byte(tile_data+WALL_TILE*64+at);
            assert(pixel==color[p] || pixel==grid);
        }
    }
    for(u16 at=0;at<768;at++){
        u8 tile=vram[at];
        if(tile>=RAM_TILES_COUNT+105 && tile<RAM_TILES_COUNT+185)
            assert(SolidPixel((at%32)*8,(at/32)*8));
    }
    puts("PASS equal goals/corner HUD: four 96-pixel openings, equal 80-pixel paddle travel, closed-goal collision and colored digits baked onto wall grid");
}
static void larger_paddles(void){
    for(u8 p=0;p<4;p++){
        for(u8 edge=0;edge<3;edge++){
            begin();ball_t *b=&balls[0];
            u8 offset=edge==0?12:edge==1?PADDLE_LENGTH+QP_CONTACT_SLOP:PADDLE_LENGTH/2-BALL_H/2;
            u16 axis=(p<2?players[p].y:players[p].x)+(u16)offset*256u;
            b->x=p<2?(p?224u:24u)*256u:axis;b->y=p<2?axis:(p==3?160u:24u)*256u;
            b->vx=p<2?(p?512:-512):0;b->vy=p<2?0:p==3?512:-512;
            s16 before=p<2?b->vx:b->vy;BallContact(0);
            assert((p<2?b->vx:b->vy)==(edge==1?before:-before));
            if(edge==2)assert((p<2?b->vy:b->vx)==0); /* centered strike */
        }
        begin();for(u8 q=0;q<4;q++)if(q!=p)players[q].type=0;
        for(u8 offset=0;offset<8;offset++){
            if(p<2)players[p].y=(64u+offset)*256u;else players[p].x=(80u+offset)*256u;
            PrepareField();s16 px=players[p].x>>8,py=players[p].y>>8;
            for(s16 y=py-1;y<=py+PaddleHeight(p);y++)for(s16 x=px-1;x<=px+PaddleWidth(p);x++){
                u8 tile=vram[(y/8)*32+x/8],at=(y&7)*8+(x&7);
                u8 pixel=tile<RAM_TILES_COUNT?ram_tiles[tile*64+at]:pgm_read_byte(tile_data+(tile-RAM_TILES_COUNT)*64+at);
                u8 color=(u8[]){7,56,192,55}[p];
                assert((pixel==color)==(x>=px && x<px+PaddleWidth(p) && y>=py && y<py+PaddleHeight(p)));
            }
        }
    }
    puts("PASS 16-pixel paddles: all orientations, matching ball hitboxes, centered deflection and pixel-exact rendering at every tile offset");
}
static void regressions(void){
    begin();assert(balls[0].timer==SERVE_DELAY && !balls[1].timer && !balls[2].timer && !balls[3].timer);
    UpdateBalls();assert(!balls[2].timer && !balls[3].timer);
    for(u8 p=0;p<4;p++){
        begin();ball_t *b=&balls[0];b->timer=1;b->x=(p==0?1:p==1?247:124)*256u;b->y=(p==2?1:p==3?183:92)*256u;
        b->vx=p==0?-1024:p==1?1024:0;b->vy=p==2?-1024:p==3?1024:0;
        UpdateBalls();assert(players[p].lives==10);assert(b->x==124*256u && b->y==92*256u);
    }
    begin();players[0].lives=1;OnScore(0,0);assert(!players[0].type && AabbSolid(0,80,8,8));
    /* Buttons previously used for shooting have no gameplay effect. */
    u16 input[4]={BTN_Y,0,0,0};begin();Simulate(input);GameState button=game;
    begin();Simulate((u16[4]){0});memcpy(button.inputs,game.inputs,4);
    assert(!memcmp(&button,&game,sizeof game));
    begin();balls[0].timer=1;balls[0].vx=128;u16 x=balls[0].x;for(u8 i=0;i<2;i++)UpdateBalls();assert(balls[0].x==x+256);
    begin();balls[0].timer=1;balls[0].x=32*256u;balls[0].y=17*256u;balls[0].vy=-1024;UpdateBalls();assert(balls[0].vy>0);
    begin();u32 h=hash();for(u16 i=0;i<100;i++)PrepareField();assert(hash()==h);
    SaveState();game.rng=0;players[0].lives=1;assert(RestoreState(0) && hash()==h);assert(!RestoreState(100));
    game.tick=65535;SaveState();game.tick=0;assert(RestoreState(65535));
    for(u16 i=0;i<13;i++){game.tick=(u16)(65528u+i);SaveState();}
    assert(RestoreState(65532) && frame==65532);assert(RestoreState(65535) && frame==65535);
    begin();for(u8 i=1;i<4;i++)players[i].type=0;players[0].lives=1;
    OnScore(0,0);assert(game_over);u16 end=game.end_tick;Simulate((u16[4]){0});assert(frame==end+1);
    puts("PASS gameplay: four goals, elimination walls, automatic respawn, fractional motion, spawning, frozen waits and snapshot stamps");
}
static void automatic_serves(void){
    net_game=0;begin();
    for(u8 i=0;i<SERVE_DELAY-2;i++){
        Simulate((u16[4]){0});assert(!balls[0].vx && !balls[0].vy);
        assert(balls[0].x==CENTER_BALL_X_PX*256u && balls[0].y==CENTER_BALL_Y_PX*256u);
    }
    Simulate((u16[4]){0});assert(balls[0].timer==1 && (balls[0].vx || balls[0].vy));
    assert(sound_event_id==SFX_SERVE && balls[1].timer==MULTIBALL_DELAY-1 && !balls[2].timer);
    for(u16 i=0;i<1100;i++)Simulate((u16[4]){0});
    assert(next_ball_to_spawn==1 && !balls[2].timer && !balls[3].timer);
    u16 pending=balls[1].timer;
    OnScore(0,0);assert(balls[0].timer==SERVE_DELAY && !balls[0].vx && !balls[0].vy);
    assert(balls[1].timer==pending);
    for(u8 i=0;i<SERVE_DELAY-1;i++)Simulate((u16[4]){0});
    assert(balls[0].timer==1 && (balls[0].vx || balls[0].vy));
    begin();for(u8 p=0;p<4;p++)if(p!=2)players[p].type=0;
    for(u8 i=0;i<SERVE_DELAY-1;i++)UpdateBalls();assert(balls[0].vy==-512);
    begin();balls[0].timer=1;balls[0].x=24u*256u;balls[0].y=92u*256u;balls[0].vx=-512;
    u8 seq=sound_event_serial;replaying=1;BallContact(0);replaying=0;
    assert(balls[0].vx>0 && sound_event_serial==seq);
    puts("PASS classic Pong: one-second automatic opening/respawn, four staged balls, alive-side serves, inert fire buttons and silent replay");
}
/* Park existing balls away from center to measure the real spawn countdowns
 * without a goal or occupied serve point changing this timing fixture. */
static void ramp_step(void){
    for(u8 b=0;b<MAX_BALLS;b++)if(balls[b].timer==1){
        balls[b].x=40u*256u;balls[b].y=40u*256u;balls[b].vx=balls[b].vy=0;
    }
    Simulate((u16[4]){0});
}
static void progressive_multiball(void){
    const u16 serve_at[4]={60,2760,5460,9060};
    net_game=0;begin();
    for(u16 tick=1;tick<=9300;tick++){
        ramp_step();
        for(u8 b=0;b<MAX_BALLS;b++)assert((balls[b].timer==1)==(tick>=serve_at[b]));
    }
    assert(next_ball_to_spawn==MAX_BALLS);
    /* The slow countdown belongs to snapshots, not the wrapping frame clock. */
    begin();frame=65000;
    for(u16 tick=0;tick<serve_at[1]-4;tick++)ramp_step();
    u16 saved=frame;SaveState();
    for(u8 tick=0;tick<8;tick++)ramp_step();
    GameState expected=game;assert(balls[1].timer==1 && next_ball_to_spawn==2);
    assert(RestoreState(saved));
    for(u8 tick=0;tick<8;tick++)ramp_step();
    assert(!memcmp(&expected,&game,sizeof game));
    /* A finished match never introduces the next difficulty stage. */
    begin();for(u8 p=2;p<4;p++)players[p].type=TYPE_DISABLED;
    players[0].lives=1;balls[1].timer=2;next_ball_to_spawn=1;OnScore(0,0);
    assert(game_over && winner_player==1);
    for(u16 tick=0;tick<300;tick++)Simulate((u16[4]){0});
    assert(balls[1].timer==2 && next_ball_to_spawn==1);
    puts("PASS gradual multiball: 45/90/150-second escalation, no early balls, wrap-safe snapshot replay and winner stops spawning");
}
#define N 1600
static u16 inputs[N][4];
static GameState reference[N+1];
static u8 used[16][4];
static void rollback(void){
    for(unsigned f=0;f<N;f++)for(unsigned s=0;s<4;s++){
        unsigned r=(f/5)*1103515245u+s*12345u;
        inputs[f][s]=((r>>8)&1?BTN_Y:0)|((r>>13)&1?BTN_LEFT:BTN_RIGHT)|((r>>15)&1?BTN_UP:BTN_DOWN);
    }
    begin();reference[0]=game;
    for(unsigned f=0;f<N;f++){Simulate(inputs[f]);reference[f+1]=game;}
    unsigned repairs=0;
    for(unsigned seat=0;seat<4;seat++){
        begin();unsigned confirmed=0;
        for(unsigned f=0;f<N;f++){
            unsigned actual=f>6?f-6:0;
            unsigned first=f;
            for(unsigned i=confirmed;i<f;i++)if(i<actual && memcmp(used[i%16],reference[i+1].inputs,4)){first=i;break;}
            if(first<f){
                assert(f-first<=8 && RestoreState(first));repairs++;
                for(unsigned i=first;i<f;i++){
                    u16 pads[4];for(unsigned s=0;s<4;s++)pads[s]=i<actual || s==seat?inputs[i][s]:actual?inputs[actual-1][s]:0;
                    SaveState();Simulate(pads);memcpy(used[i%16],pad,4);
                }
            }
            confirmed=actual;
            u16 pads[4];for(unsigned s=0;s<4;s++)pads[s]=s==seat?inputs[f][s]:actual?inputs[actual-1][s]:0;
            SaveState();Simulate(pads);memcpy(used[f%16],pad,4);
        }
        assert(RestoreState(N-7));
        for(unsigned i=N-7;i<N;i++)Simulate(inputs[i]);
        assert(!memcmp(&game,&reference[N],sizeof game));
    }
    printf("PASS rollback: four peers, %u corrections, 1600 steps each, exact whole-state convergence\n",repairs);
}
static void field_counter_reads(void){
    extern void Test_FieldReads(const u16*,u8);
    const u16 rollover[]={0x01ff,0x0100,0x0100,0x0100};
    Test_FieldReads(rollover,4);assert(VideoFields()==0x0100);
    const u16 second_torn[]={0x00ff,0x01ff,0x0100,0x0100};
    Test_FieldReads(second_torn,4);assert(VideoFields()==0x0100);
    const u16 wrap[]={65535,0,0,0};Test_FieldReads(wrap,4);assert(VideoFields()==0);
    puts("PASS field clock: torn low-byte rollover reads and whole-counter wrap cannot fabricate a backward or extra simulation tick");
}
static void bot_controls(void){
    net_game=0;
    for(u8 p=0;p<4;p++){
        begin();players[p].type=TYPE_CPU;
        u8 human=(p+1)&3;pad[p]=p<2?BTN_DOWN:BTN_RIGHT;
        pad[human]=human<2?BTN_DOWN:BTN_RIGHT;
        u16 before=p<2?players[p].y:players[p].x;
        u16 human_before=human<2?players[human].y:players[human].x;
        UpdatePaddles();
        assert((p<2?players[p].y:players[p].x)==before+QP_PADDLE_SPEED*256u);
        assert((human<2?players[human].y:players[human].x)==human_before+QP_PADDLE_SPEED*256u);
        /* Fresh observations point toward the near end of this goal. */
        ball_t *b=&balls[0];b->timer=1;
        b->x=(p<2?120:P34_MIN_X)*256u;b->y=(p<2?P12_MIN_Y:92)*256u;
        b->vx=p<2?(p?-512:512)*-1:0;b->vy=p<2?0:p==2?-512:512;
        u8 toward=p<2?BTN_UP:BTN_LEFT;
        assert(CpuGetPad(p)==toward);
        u8 target=ai[p].target,wait=ai[p].react;
        assert(wait>=12 && wait<=23);
        if(p<2)b->y=P12_MAX_Y*256u;else b->x=P34_MAX_X*256u;
        /* An abrupt ball change cannot update a committed target early. */
        for(u8 i=0;i<wait;i++){
            assert(CpuGetPad(p)==toward && ai[p].target==target);
        }
        assert(!CpuGetPad(p));
        for(u8 i=0;i<AI_SETTLE_FRAMES;i++)assert(!CpuGetPad(p));
        assert(CpuGetPad(p)==(p<2?BTN_DOWN:BTN_RIGHT));
        ai[p].react=0;b->timer=0;assert(!CpuGetPad(p));
    }
    begin();for(u8 p=0;p<4;p++)players[p].type=TYPE_CPU;
    SaveState();
    for(u8 i=0;i<120;i++){u16 inputs[4];for(u8 p=0;p<4;p++)inputs[p]=CpuGetPad(p);Simulate(inputs);}
    GameState expected=game;assert(RestoreState(0));
    for(u8 i=0;i<120;i++){u16 inputs[4];for(u8 p=0;p<4;p++)inputs[p]=CpuGetPad(p);Simulate(inputs);}
    assert(!memcmp(&expected,&game,sizeof game));
    puts("PASS joypad bots: equal human/bot movement speed on all sides, delayed target changes, idle stops and deterministic brain/RNG replay");
}
static void bot_interception_benchmark(void){
    unsigned trials[4]={0},saves[4]={0};
    net_game=0;
    for(u8 p=0;p<4;p++)for(u8 d=0;d<3;d++)for(u8 speed=2;speed<=4;speed+=2)
    for(s8 slope=-1;slope<=1;slope++)for(u8 impact=0;impact<=80;impact+=10)for(u8 start=0;start<=80;start+=20){
        u8 distance=(u8[]){32,64,112}[d],travel=distance/speed;
        s16 plane=(p<2?P12_MIN_Y:P34_MIN_X)+impact;
        s16 tangent=slope*384,origin=plane-(tangent*travel)/256;
        if(origin<16 || origin>(p<2?168:232))continue;
        begin();next_ball_to_spawn=4;players[p].type=TYPE_CPU;
        if(p<2)players[p].y=(P12_MIN_Y+start)*256u;else players[p].x=(P34_MIN_X+start)*256u;
        ball_t *ball=&balls[0];ball->timer=1;
        ball->x=(p<2?(p==0?24+distance:224-distance):origin)*256u;
        ball->y=(p<2?origin:(p==2?24+distance:160-distance))*256u;
        ball->vx=p<2?(p==0?-speed:speed)*256:tangent;
        ball->vy=p<2?tangent:(p==2?-speed:speed)*256;
        trials[p]++;
        for(u8 tick=0;tick<travel+16 && players[p].lives==11;tick++){
            u16 input[4]={0};input[p]=CpuGetPad(p);Simulate(input);
            s16 normal=p<2?ball->vx:ball->vy;
            if(normal*(p==0 || p==2?-1:1)<0){saves[p]++;break;}
        }
    }
    for(u8 p=0;p<4;p++)assert(saves[p]*100>trials[p]*30 && saves[p]*100<trials[p]*85);
    printf("BOT interception fixture: saves/trials %u/%u %u/%u %u/%u %u/%u\n",saves[0],trials[0],saves[1],trials[1],saves[2],trials[2],saves[3],trials[3]);
}
static void bot_motion_probe(void){
    unsigned stationary_moves=0,stationary_reversals=0,drift_reversals=0;
    for(u8 p=0;p<4;p++)for(u8 drifting=0;drifting<2;drifting++){
        net_game=0;begin();players[p].type=TYPE_CPU;
        if(p<2)players[p].y=P12_MAX_Y*256u;else players[p].x=P34_MAX_X*256u;
        ball_t *b=&balls[0];b->timer=1;
        b->x=(p<2?120:P34_MIN_X+24)*256u;b->y=(p<2?P12_MIN_Y+24:92)*256u;
        b->vx=p<2?(p?512:-512):0;b->vy=p<2?0:p==2?-512:512;
        s8 previous=0;u16 last_moved=0;
        for(u16 tick=0;tick<300;tick++){
            /* Freeze the approach distance to isolate tracking chatter. The
             * second case moves its observed axis slowly in one direction. */
            if(drifting){u16 at=((p<2?P12_MIN_Y:P34_MIN_X)+4)*256u+tick*64u;if(p<2)b->y=at;else b->x=at;}
            memset(pad,0,4);pad[p]=CpuGetPad(p);u8 negative=p<2?BTN_UP:BTN_LEFT,positive=p<2?BTN_DOWN:BTN_RIGHT;
            s8 direction=pad[p]&negative?-1:pad[p]&positive?1:0;
            if(direction){
                if(!drifting && tick>=60)stationary_moves++;
                if(previous && previous!=direction){
                    assert(tick-last_moved>=AI_SETTLE_FRAMES+1);
                    if(drifting)drift_reversals++;else stationary_reversals++;
                }
                previous=direction;last_moved=tick;
            }
            UpdatePaddles();frame++;
        }
    }
    assert(!stationary_moves && !stationary_reversals && drift_reversals<=4);
    printf("BOT motion fixture: stationary extra moves=%u reversals=%u; monotonic-drift reversals=%u\n",stationary_moves,stationary_reversals,drift_reversals);
}
int main(void){equal_goals_and_corner_scores();larger_paddles();regressions();automatic_serves();progressive_multiball();rollback();field_counter_reads();bot_controls();bot_interception_benchmark();bot_motion_probe();return 0;}
