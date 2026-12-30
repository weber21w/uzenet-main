#include "hud.h"
#include "hud_tiles.h"
#include "uzeswos_config.h"
#include "swos.h"
#include "tactics_assets.h"
#ifndef UZESWOS_HOST
#include <avr/pgmspace.h>
#define HUD_STR(s) PSTR(s)
#define HUD_READ(p) ((char)pgm_read_byte(p))
#else
#define HUD_STR(s) (s)
#define HUD_READ(p) (*(p))
#endif

u8 hudVram[HUD_PAGES][HUD_PAGE_BYTES];
volatile u8 hudFrontPage;
static u8 hudBuildPage;

static u8 glyph(char c){
    u8 v=(u8)c;
    /* Pass 23I compact font: preserve the scanout's 64-byte/tile format, but
     * remap only characters UzeSWOS actually displays. Lowercase team names
     * are folded to uppercase; unsupported punctuation becomes a space. */
    if(v>='a'&&v<='z')v=(u8)(v-('a'-'A'));
    if(v==' ')return 0u;
    if(v>='0'&&v<='9')return (u8)(1u+v-'0');
    if(v>='A'&&v<='Z')return (u8)(11u+v-'A');
    switch(v){
        case ':':return 37u; case '-':return 38u; case '/':return 39u;
        case '>':return 40u; default:return 0u;
    }
}
static void put(u8 col,u8 row,char c){
    if(col<HUD_COLS&&row<HUD_ROWS) hudVram[hudBuildPage][(u8)(row*HUD_COLS+col)]=glyph(c);
}
static void put2(u8 col,u8 row,u8 v){put(col,row,(char)('0'+((v/10u)%10u)));put((u8)(col+1u),row,(char)('0'+(v%10u)));}

static void putTactic(u8 col,u8 row,u8 id){
    const char *s=HUD_STR("442");
    switch(id){
        case SWOS_TACTIC_541:s=HUD_STR("541");break; case SWOS_TACTIC_451:s=HUD_STR("451");break;
        case SWOS_TACTIC_532:s=HUD_STR("532");break; case SWOS_TACTIC_352:s=HUD_STR("352");break;
        case SWOS_TACTIC_433:s=HUD_STR("433");break; case SWOS_TACTIC_424:s=HUD_STR("424");break;
        case SWOS_TACTIC_343:s=HUD_STR("343");break; case SWOS_TACTIC_SWEEP:s=HUD_STR("SWP");break;
        case SWOS_TACTIC_523:s=HUD_STR("523");break; case SWOS_TACTIC_ATTACK:s=HUD_STR("ATK");break;
        case SWOS_TACTIC_DEFEND:s=HUD_STR("DEF");break; default:break;
    }
    HUD_Text(col,row,s);
}

static void putPitch(u8 col,u8 row,u8 id){
    const char *s=HUD_STR("NRM");
    switch(id){
        case SWOS_PITCH_FROZEN:s=HUD_STR("FRZ");break; case SWOS_PITCH_MUDDY:s=HUD_STR("MUD");break;
        case SWOS_PITCH_WET:s=HUD_STR("WET");break; case SWOS_PITCH_SOFT:s=HUD_STR("SFT");break;
        case SWOS_PITCH_DRY:s=HUD_STR("DRY");break; case SWOS_PITCH_HARD:s=HUD_STR("HRD");break; default:break;
    }
    HUD_Text(col,row,s);
}

void HUD_Init(void){hudFrontPage=0;hudBuildPage=1;for(u8 p=0;p<2;p++)for(u8 i=0;i<HUD_PAGE_BYTES;i++)hudVram[p][i]=0;}
void HUD_Clear(void){hudBuildPage=(u8)(hudFrontPage^1u);for(u8 i=0;i<HUD_PAGE_BYTES;i++)hudVram[hudBuildPage][i]=0;}
void HUD_Text(u8 col,u8 row,const char *s){
    char c;
    while(col<HUD_COLS && (c=HUD_READ(s))!=0){put(col++,row,c);s++;}
}
void HUD_TextRam(u8 col,u8 row,const char *s){
    char c;
    while(col<HUD_COLS && (c=*s++)!=0)put(col++,row,c);
}
void HUD_Status(u8 s0,u8 s1,u16 seconds,u8 paused,u8 restartType,u8 restartTeam,u8 cardType,u8 cardPlayer,u8 matchPhase,u8 pendingSubPlayer){
    u16 units=(u16)(seconds*45u);u16 mins=(u16)(units/SWOS_HALF_SECONDS);u16 rem=(u16)(units%SWOS_HALF_SECONDS);u8 secs=(u8)((rem*60u)/SWOS_HALF_SECONDS),injuredDown=SWOS_NO_OWNER;
    HUD_Clear();
    for(u8 i=0;i<SWOS_PLAYER_COUNT;i++)if((swosMatch.players[i].flags&SWOS_PLAYER_INJURED)&&(swosMatch.players[i].phase&SWOS_PHASE_DOWN)){injuredDown=i;break;}
    HUD_Text(0,0,HUD_STR("SWOS BLUE ")); put(10,0,(char)('0'+(s0%10u))); put(11,0,'-'); put(12,0,(char)('0'+(s1%10u))); HUD_Text(14,0,HUD_STR("RED"));
    put2(19,0,(u8)(mins%100u)); put(21,0,':'); put2(22,0,secs);
    if(swosMatch.showStats&0x80u){
        u8 v=(u8)(swosMatch.showStats&0x0fu);
        if(swosMatch.showStats&0x10u){
            u8 benchPos=swosMatch.substitutionTimer;
            if(swosMatch.substitutions[0]>=SWOS_MAX_SUBSTITUTIONS){
                HUD_Text(0,1,HUD_STR("SUBS USED 3/3  B EXIT"));
            }else{
                HUD_Text(0,1,HUD_STR("SUB "));put2(4,1,(u8)(v+1u));HUD_Text(6,1,HUD_STR(">B"));put2(8,1,(u8)(benchPos+1u));
                HUD_Text(11,1,HUD_STR(" U/D L/R A OK"));
            }
        }else{
            HUD_Text(0,1,HUD_STR("TACT "));putTactic(5,1,v);HUD_Text(9,1,HUD_STR(" L/R A OK Y SUB"));
        }
        return;
    }
    if(swosMatch.showStats>0u && swosMatch.showStats<4u){
        if(swosMatch.showStats==1u){
            u16 total=(u16)(swosMatch.possessionTicks[0]+swosMatch.possessionTicks[1]);
            u8 p0=total?(u8)(((unsigned long)swosMatch.possessionTicks[0]*100ul)/total):50u;
            HUD_Text(0,1,HUD_STR("SHT "));put2(4,1,swosMatch.goalAttempts[0]);put(6,1,'/');put2(7,1,swosMatch.onTarget[0]);
            put(9,1,'-');put2(10,1,swosMatch.goalAttempts[1]);put(12,1,'/');put2(13,1,swosMatch.onTarget[1]);
            HUD_Text(16,1,HUD_STR("POS "));put2(20,1,p0);put(22,1,'-');put2(23,1,(u8)(100u-p0));
        }else if(swosMatch.showStats==2u){
            HUD_Text(0,1,HUD_STR("COR "));put2(4,1,swosMatch.cornersWon[0]);put(6,1,'-');put2(7,1,swosMatch.cornersWon[1]);
            HUD_Text(10,1,HUD_STR("FOU "));put2(14,1,swosMatch.fouls[0]);put(16,1,'-');put2(17,1,swosMatch.fouls[1]);
            HUD_Text(20,1,HUD_STR("BK "));put(23,1,(char)('0'+(swosMatch.bookings[0]%10u)));put(24,1,'-');put(25,1,(char)('0'+(swosMatch.bookings[1]%10u)));
        }else{
            HUD_Text(0,1,HUD_STR("T B"));putTactic(3,1,swosMatch.teamTactic[0]);
            HUD_Text(7,1,HUD_STR("R"));putTactic(8,1,swosMatch.teamTactic[1]);
            HUD_Text(12,1,HUD_STR("P"));putPitch(13,1,SWOS_GetPitchType());
        }
        return;
    }
    if(paused)HUD_Text(0,1,HUD_STR("PAUSED  START RESUME"));
    else if(matchPhase==SWOS_MATCH_FULLTIME){
        if(swosMatch.penaltyAttempts[0]||swosMatch.penaltyAttempts[1]){
            HUD_Text(0,1,HUD_STR("FULL TIME PENS "));put(15,1,(char)('0'+(swosMatch.penaltyGoals[0]%10u)));put(16,1,'-');put(17,1,(char)('0'+(swosMatch.penaltyGoals[1]%10u)));
        }else HUD_Text(0,1,HUD_STR("FULL TIME"));
    }
    else if(matchPhase==SWOS_MATCH_HALFTIME)HUD_Text(0,1,HUD_STR("HALF TIME  A/B CONTINUE"));
    else if(matchPhase==SWOS_MATCH_EXTRA_TIME)HUD_Text(0,1,HUD_STR("EXTRA TIME  A/B CONTINUE"));
    else if(matchPhase==SWOS_MATCH_EXTRA_HALFTIME)HUD_Text(0,1,HUD_STR("ET HALF TIME  A/B CONTINUE"));
    else if(matchPhase==SWOS_MATCH_PENALTIES){
        HUD_Text(0,1,HUD_STR("PENS "));put(5,1,(char)('0'+(swosMatch.penaltyGoals[0]%10u)));put(6,1,'-');put(7,1,(char)('0'+(swosMatch.penaltyGoals[1]%10u)));
        HUD_Text(9,1,swosMatch.penaltyTeam?HUD_STR("RED"):HUD_STR("BLUE"));HUD_Text(14,1,swosMatch.penaltyLive?HUD_STR(" LIVE"):HUD_STR(" A KICK"));
    }
    else if(swosMatch.goalNetEnd&SWOS_GOAL_SEQUENCE_FLAG){
        HUD_Text(0,1,(swosMatch.goalNetEnd&SWOS_GOAL_TEAM_FLAG)?HUD_STR("RED GOAL"):HUD_STR("BLUE GOAL"));
    }
    else if(cardType){
        if(swosMatch.refereeState==SWOS_REF_BOOKING){
            HUD_Text(0,1,(cardPlayer>=11u)?HUD_STR("RED "):HUD_STR("BLUE "));
            put2(5,1,(u8)((cardPlayer%11u)+1u));
            if(cardType==1u)HUD_Text(8,1,HUD_STR("YELLOW CARD"));
            else if(cardType==2u)HUD_Text(8,1,HUD_STR("RED CARD"));
            else HUD_Text(8,1,HUD_STR("2ND YELLOW - OFF"));
        }else if(swosMatch.refereeState==SWOS_REF_WAITING_PLAYER||swosMatch.refereeState==SWOS_REF_ABOUT_TO_BOOK){
            HUD_Text(0,1,HUD_STR("REFEREE WAITING PLAYER"));
        }else HUD_Text(0,1,HUD_STR("FOUL - REFEREE"));
    }else if(pendingSubPlayer<SWOS_PLAYER_COUNT){
        HUD_Text(0,1,(pendingSubPlayer>=11u)?HUD_STR("RED "):HUD_STR("BLUE "));
        put2(5,1,(u8)((pendingSubPlayer%11u)+1u));
        if(swosMatch.substitutionTimer<45u)HUD_Text(8,1,HUD_STR("SUBSTITUTE - WAIT"));
        else if(swosMatch.substitutionTimer&0x80u)HUD_Text(8,1,HUD_STR("SUBSTITUTE ON"));
        else HUD_Text(8,1,HUD_STR("SUBSTITUTE OFF"));
    }else if(injuredDown<SWOS_PLAYER_COUNT){
        HUD_Text(0,1,(injuredDown>=11u)?HUD_STR("RED "):HUD_STR("BLUE "));
        put2(5,1,(u8)((injuredDown%11u)+1u));HUD_Text(8,1,HUD_STR("INJURY - DOWN"));
    }else if(restartType){
        HUD_Text(0,1,restartTeam?HUD_STR("RED "):HUD_STR("BLUE "));
        if(restartType==1u)HUD_Text(5,1,HUD_STR("THROW IN"));
        else if(restartType==2u)HUD_Text(5,1,HUD_STR("CORNER"));
        else if(restartType==3u)HUD_Text(5,1,HUD_STR("GOAL KICK"));
        else if(restartType==4u)HUD_Text(5,1,HUD_STR("KICK OFF"));
        else if(restartType==5u)HUD_Text(5,1,HUD_STR("FREE KICK"));
        else if(restartType==6u)HUD_Text(5,1,HUD_STR("PENALTY"));
    }else if(swosMatch.ball.owner<SWOS_PLAYER_COUNT && (swosMatch.players[swosMatch.ball.owner].flags&SWOS_ROLE_MASK)==0u){
        HUD_Text(0,1,(swosMatch.ball.owner>=SWOS_TEAM_SIZE)?HUD_STR("RED KEEPER BALL"):HUD_STR("BLUE KEEPER BALL"));
        if(swosMatch.ball.owner<SWOS_TEAM_SIZE && swosMatch.ball.ownerTicks>=SWOS_KEEPER_MIN_HOLD_TICKS)HUD_Text(17,1,HUD_STR("A KICK B PASS"));
    }else HUD_Text(0,1,HUD_STR("30HZ A KICK/TACK B PASS/SW"));
}

u8 *HUD_Scratch(void){return hudVram[(u8)(hudFrontPage^1u)];}
void HUD_Publish(void){hudFrontPage=hudBuildPage;}
