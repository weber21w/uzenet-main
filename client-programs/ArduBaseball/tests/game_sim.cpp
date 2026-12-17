// Whole-game simulation of the unmodified baseball rules on the build machine.
// tests/test_games.py compiles it; drawing and sound are stubbed out.
#include "Soccer/Engine.h"
#include "Baseball/Baseball.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
Engine engine;UzeboxPlatform Platform;Renderer::Renderer(){}
void Renderer::drawPerson(int){}
void Renderer::drawText(const Font&,const char*,int16_t,int16_t,uint8_t,bool){}
void Renderer::drawNumber(uint16_t,int16_t,int16_t){}
extern const Font smallFont={0,0,0,0,0};
#define SOUND(n) const uint16_t Sounds::n[]={0};
SOUND(kick)SOUND(largeKick)SOUND(bounce)SOUND(slide)SOUND(whistle)SOUND(goal)SOUND(win)SOUND(lose)
static const uint16_t* lastSound;
void UzeboxPlatform::playSound(const uint16_t* sound){lastSound=sound;}
u8 radarPixels[186],radarMode,hudTiles[29];
extern const uint8_t* const baseballTiles=0;
extern const uint8_t* const baseballMap=0;
static long homerSum,homerCount,homerMin=999,homerMax,saves;
void UzeboxPlatform::saveResult(int8_t,uint16_t){saves++;}
void setGrassScroll(int16_t){}
void drawDirt(){}
void drawHudText(const char*,uint8_t){}
void drawBitmap(int16_t,int16_t,const uint8_t*,uint8_t,uint8_t){}
void fillRect(int16_t,int16_t,uint8_t,uint8_t,uint8_t){}

void Baseball::drawCloseUp(){}

static Baseball& B=baseball;
struct Totals { long games,unfinished,pa,k,walks,homers,runs,longestHalf,fouls,hits,fair; } sum[2];
static long plays,shared,lost,wrongEnding,losses;
// Steals and pickoffs by the batting side: [computer or human][tries, caught].
static long steals[2][2],pickoffs[2][2],hitBatters[2],errors[2],tiredness[2][5],relievers[2];

static void start(int white,int red,int players,int hard,int length) {
    memset(&engine,0,sizeof engine);memset(&Platform,0,sizeof Platform);
    engine.sessionPlayers=players;engine.teamMask=2;
    engine.settings.flags=3;engine.settings.difficulty=hard;engine.settings.matchHalfLength=length;
    engine.teams[0].init(engine.people,white);engine.teams[1].init(engine.people+5,red);
    engine.gameState=GameState_Playing;Platform.mode=players==2?UzeboxPlatform::LocalTwo:UzeboxPlatform::Solo;B.reset();
}
static void tick(uint16_t a,uint16_t b=0) {
    memcpy(Platform.lastInputState,Platform.inputState,sizeof Platform.inputState);
    Platform.inputState[0]=a;Platform.inputState[1]=b;
    B.update();engine.frameCount++;
}
static int live() { return __builtin_popcount(B.active); }
// Select is ignored by the rules, but varies otherwise identical games.
static uint16_t noise() { return rand()&1?Input_Btn_Select:0; }

enum Policy { Computer, Perfect, Casual, Random };
static int toward(int from,int to,int less,int more){return from<to?more:from>to?less:0;}
// People see the pitch coming, so they chase where it will cross with some
// error. Perfect knows; Casual misjudges timing and place; Random mashes.
static uint16_t human(Policy policy,int team) {
    static int late,wrongX,wrongY,effort,goalX,goalY,type;static bool take,power;static int jump;static bool early;static uint16_t held[2];
    if(policy==Random){if(rand()%8==0)held[team]=(1u<<(rand()%10))&~0x40;return held[team];}
    uint16_t in=noise();
    if(B.batting()==team) {
        if(B.phase==Baseball::Ready && !B.wind){
            auto off=[](int n){return rand()%(n+1)-rand()%(n+1);};
            late=policy==Perfect?0:off(4);wrongX=policy==Perfect?0:off(8);wrongY=policy==Perfect?0:off(8);
            power=policy==Perfect||rand()%3==0;take=rand()%100<70;
            jump=rand()%100<15?4+rand()%8:0;early=rand()%100<4;
        }
        if(jump && B.phase==Baseball::Ready && B.wind==jump)in|=Input_Btn_L;
        if(early && B.phase==Baseball::Ready && B.ticks==15)in|=Input_Btn_L;
        if(B.phase==Baseball::Live && !B.kind && B.ticks>4 && early)in|=Input_Btn_B;
        if(B.phase==Baseball::Pitch) {
            bool strike=abs(B.aim+B.bend)<=8 && abs(B.aimY)<=8;
            if(policy==Perfect || B.ticks>8) // Nobody can judge the pitch at once.
                in|=toward(B.batX,B.aim+B.bend+wrongX,Input_Dpad_Left,Input_Dpad_Right)|toward(B.batY,B.aimY+wrongY,Input_Dpad_Up,Input_Dpad_Down);
            if(B.ticks+1==B.pitchLength-3+late && (strike || !take))in|=power?Input_Btn_X:Input_Btn_B;
        }
        if(B.phase==Baseball::Live && B.owner==255)in|=Input_Btn_A;
    } else if(B.phase==Baseball::Ready) {
        const uint16_t buttons[]={Input_Btn_B,Input_Btn_X,Input_Btn_Y};
        if(B.ticks<=2){goalX=rand()%21-10;goalY=rand()%21-10;effort=10+rand()%14;type=rand()%3;}
        in|=toward(B.aim,goalX,Input_Dpad_Left,Input_Dpad_Right)|toward(B.aimY,goalY,Input_Dpad_Up,Input_Dpad_Down);
        if(!B.wind && B.ticks%16==0 && (B.stealing(1)||B.stealing(2)))in|=Input_Btn_A;
        else if(!B.wind && B.ticks==10 && B.fatigue(team)>=3)in|=Input_Btn_R;
        else if(B.ticks>=35 && B.wind<effort)in|=buttons[type];
    } else if(B.phase==Baseball::Live && B.owner!=255 && B.ticks%12==0){
        in|=Input_Btn_A;
        if(!B.kind)for(int n=1;n<3;n++)if(B.active>>n&1 && B.runner[n]&255)in=B.target[n]==1?Input_Btn_A:B.target[n]==2?Input_Btn_X:Input_Btn_Y;
    }
    return in;
}
static void play(Policy white,Policy red,int hard,int length,long limit=200000) {
    start(white?Team::LocalPlayer:Team::ComputerPlayer,red?Team::RemotePlayer:Team::ComputerPlayer,red?2:1,hard,length);
    long t=0,halfStart=0;int phase=-1,half=0,side=0,order[2]={0,0};bool seen=false;long* tally=0;int outs=0;
    while(engine.gameState==GameState_Playing && t<limit) {
        uint16_t a=white?human(white,0):noise(),b=red?human(red,1):0;
        int batting=B.batting(),before=engine.teams[batting].score;
        tick(a,b);t++;
        if(B.half!=half){sum[side].longestHalf=std::max(sum[side].longestHalf,t-halfStart);half=B.half;side=half&1;halfStart=t;}
        for(int n=0;n<2;n++){sum[n].pa+=(uint8_t)(B.order[n]-order[n]);order[n]=B.order[n];}
        if(B.phase==Baseball::Live && B.bobble==18)errors[batting^1]++;
        if(B.phase==Baseball::Live) {
            if(phase!=Baseball::Live){plays++;seen=false;outs=B.outs;tally=B.kind?0:(phase==Baseball::Ready?pickoffs:steals)[(batting?red:white)!=Computer];if(tally)++*tally;}
            if(!seen)for(int n=0;n<4;n++)for(int k=n+1;k<4;k++)
                if((B.active>>n&1)&&(B.active>>k&1)&&B.runner[n]>=B.runner[k]){seen=true;shared++;}
        }
        if(B.phase==Baseball::Dead && phase!=Baseball::Dead) {
            if(tally && B.outs>outs)tally[1]++;
            tally=0;
            if(!strcmp(B.message,"HOME RUN")){sum[batting].homers++;homerSum+=B.homer;homerCount++;homerMin=(std::min)(homerMin,long(B.homer));homerMax=(std::max)(homerMax,long(B.homer));}
            if(!strcmp(B.message,"STRIKEOUT"))sum[batting].k++;
            if(!strcmp(B.message,"WALK"))sum[batting].walks++;
            if(!strcmp(B.message,"HIT BY PITCH"))hitBatters[batting^1]++;
            if(!strcmp(B.message,"FOUL"))sum[batting].fouls++;
            if(phase==Baseball::Live && !strcmp(B.message,"SAFE") && live()!=__builtin_popcount(B.bases)+engine.teams[batting].score-before)lost++;
        }
        if(B.phase==Baseball::Pitch && phase!=B.phase)tiredness[batting^1][B.fatigue(batting^1)]++;
        phase=B.phase;
    }
    if(engine.gameState==GameState_Results) {
        bool defeat=!red && engine.teams[0].score<engine.teams[1].score;
        losses+=defeat;wrongEnding+=lastSound!=(defeat?Sounds::lose:Sounds::win);
    }
    sum[side].longestHalf=std::max(sum[side].longestHalf,t-halfStart);
    for(int n=0;n<2;n++){relievers[n]+=B.relief[n];sum[n].games++;sum[n].runs+=engine.teams[n].score;sum[n].fair+=engine.teams[n].stats[0];sum[n].hits+=engine.teams[n].stats[1];sum[n].unfinished+=engine.gameState==GameState_Playing;}
}
static void clear() { memset(sum,0,sizeof sum);memset(steals,0,sizeof steals);memset(pickoffs,0,sizeof pickoffs);memset(tiredness,0,sizeof tiredness);memset(relievers,0,sizeof relievers);memset(hitBatters,0,sizeof hitBatters);memset(errors,0,sizeof errors); }
static void mishaps(){printf("    per game: hit batters %.2f by white, %.2f by red; errors %.2f by white, %.2f by red\n",double(hitBatters[0])/sum[0].games,double(hitBatters[1])/sum[0].games,double(errors[0])/sum[0].games,double(errors[1])/sum[0].games);}
static void arms(){for(int n=0;n<2;n++){double t=0;for(long v:tiredness[n])t+=v;printf("    %s pitching: %.1f pitches/game, %.2f relievers, strength 4-0:",n?"red":"white",t/sum[0].games,double(relievers[n])/sum[0].games);for(long v:tiredness[n])printf(" %.0f%%",100*v/t);puts("");}}
static void running(){for(int n=0;n<2;n++)if(steals[n][0])printf("    %s running: %.2f steals/game, %.0f%% caught; %.2f pickoff throws/game, %.0f%% out\n",n?"human":"computer",double(steals[n][0])/sum[0].games,100.*steals[n][1]/steals[n][0],double(pickoffs[n][0])/sum[0].games,pickoffs[n][0]?100.*pickoffs[n][1]/pickoffs[n][0]:0.);}
static void report(const char* name,int n) {
    Totals& s=sum[n];double pa=s.pa?s.pa:1;
    printf("%-34s runs/game %5.2f  K %5.1f%%  BB %4.1f%%  HR %5.1f%%  hits/fair %.2f  fouls/PA %.2f  longest half %4.0fs  unfinished %ld/%ld\n",
        name,double(s.runs)/s.games,100*s.k/pa,100*s.walks/pa,100*s.homers/pa,s.fair?double(s.hits)/s.fair:0.,s.fouls/pa,s.longestHalf/30.,s.unfinished,s.games);
}
int main(int argc,char** argv) {
    int games=argc>1?atoi(argv[1]):200;srand(1);
    const char* level[]={"NORMAL","HARD"};char name[64];double cpuRuns[2],cpuK[2],humanRuns[2];long unfinished=0;
    for(int hard=0;hard<2;hard++) {
        clear();for(int g=0;g<games;g++)play(Computer,Computer,hard,3);
        Totals both=sum[0];both.games+=sum[1].games;both.pa+=sum[1].pa;both.k+=sum[1].k;both.walks+=sum[1].walks;both.homers+=sum[1].homers;both.runs+=sum[1].runs;both.fouls+=sum[1].fouls;both.hits+=sum[1].hits;both.fair+=sum[1].fair;
        both.longestHalf=std::max(both.longestHalf,sum[1].longestHalf);both.unfinished+=sum[1].unfinished;sum[0]=both;
        snprintf(name,sizeof name,"CPU v CPU, 9 inn, %s",level[hard]);report(name,0);running();unfinished+=sum[0].unfinished;
    }
    for(int hard=0;hard<2;hard++) {
        clear();for(int g=0;g<games;g++)play(Casual,Computer,hard,3);
        snprintf(name,sizeof name,"casual human batting, %s",level[hard]);report(name,0);
        snprintf(name,sizeof name,"  CPU batting v that human, %s",level[hard]);report(name,1);running();arms();mishaps();
        humanRuns[hard]=double(sum[0].runs)/games;cpuRuns[hard]=double(sum[1].runs)/games;cpuK[hard]=double(sum[1].k)/sum[1].pa;
        unfinished+=sum[0].unfinished;
    }
    for(int hard=0;hard<2;hard++) {
        clear();for(int g=0;g<games/4+1;g++)play(Perfect,Computer,hard,0);
        snprintf(name,sizeof name,"always-perfect power, 3 inn, %s",level[hard]);report(name,0);arms();unfinished+=sum[0].unfinished;
    }
    long simulated=plays;
    printf("HOME RUNS %ld, %ld to %ld feet, average %ld; solo results saved %ld\n",homerCount,homerMin,homerMax,homerSum/homerCount,saves);
    for(int hard=0;hard<2;hard++)for(int g=0;g<games;g++)play(Random,Random,hard,3,60000);
    printf("RUNNERS random two-player plays=%ld; all plays=%ld shared/overtaken base=%ld lost at settle=%ld\n",plays-simulated,plays,shared,lost);
    // What each pitch does to the computer batter, over every aim and order.
    for(int hard=0;hard<2;hard++)for(int type=0;type<3;type++) {
        int r[2][5]={};
        for(int aim=-14;aim<=14;aim+=2)for(int high=-12;high<=12;high+=4)for(int order=0;order<9;order++)for(int rep=0;rep<3;rep++) {
            start(Team::ComputerPlayer,Team::RemotePlayer,2,hard,0);B.order[0]=order;
            for(int i=0;i<31;i++)tick(noise());
            B.aim=aim;B.aimY=high;B.wind=20;B.pitch(type);bool swung=false;int res=-1;
            for(int i=0;i<90&&res<0;i++){tick(noise());swung|=B.swing;
                if(B.phase==Baseball::Live)res=0;else if(B.phase==Baseball::Dead)res=1;
                else if(B.strikes)res=swung?2:3;else if(B.balls)res=4;}
            r[abs(aim)>8||abs(high)>8][res]++;
        }
        for(int edge=0;edge<2;edge++){double t=0;for(int i=0;i<5;i++)t+=r[edge][i];
            printf("PITCH %-6s %-9s %-6s in play %4.1f%% foul %4.1f%% whiff %4.1f%% looking %4.1f%% ball %4.1f%%\n",level[hard],type==2?"changeup":type?"curve":"fastball",edge?"ball":"strike",100*r[edge][0]/t,100*r[edge][1]/t,100*r[edge][2]/t,100*r[edge][3]/t,100*r[edge][4]/t);}
    }
    bool strict=argc>2;
    if(strict) {
        bool ok=!shared && !lost && !wrongEnding && losses;
        if(argv[2][0]>='b')ok=ok && cpuK[0]>.03;
        if(argv[2][0]>='c')ok=ok && cpuRuns[1]>cpuRuns[0]*1.2 && humanRuns[1]<humanRuns[0];
        if(argv[2][0]>='d')ok=ok && !unfinished;
        puts(ok?"PASS whole-game simulation":"FAIL whole-game simulation");return !ok;
    }
}
