/* Original-ROM period handoffs captured from unmodified ROM (Intermission exited via Start). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
extern int nhl_native_main(void);
extern uint8_t host_input[28],native_initialized,native_humans,native_start_block;
extern uint8_t native_finished,native_period_pending,native_pause_state;
extern uint32_t model_ro_base,model_fault;
void native_ro_prepare(void);
static uint8_t *ro;static unsigned ro_bytes;
int __flash_read(unsigned off,void *out,unsigned n){
 if(off<0x40000||off-0x40000>ro_bytes||n>ro_bytes-(off-0x40000))return -1;
 memcpy(out,ro+off-0x40000,n);return 0;
}
static unsigned word(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
extern uint16_t native_music_left;
void native_control_restore(uint16_t);
void nhl_test_next_period(void);
int main(int argc,char**argv){
 if(argc!=3)return 2;
 FILE*f=fopen(argv[1],"rb");if(!f)return 2;fseek(f,0,SEEK_END);ro_bytes=ftell(f);rewind(f);ro=malloc(ro_bytes);if(fread(ro,1,ro_bytes,f)!=ro_bytes)return 2;fclose(f);
 f=fopen(argv[2],"rb");if(!f)return 2;uint8_t header[14];struct G expected;
 if(fread(header,1,14,f)!=14||memcmp(header,"NH94PC01",8)||word(header+8)!=sizeof(g)||fread(&g,1,sizeof(g),f)!=sizeof(g)||fread(&expected,1,sizeof(g),f)!=sizeof(g))return 2;fclose(f);
 model_ro_base=0x40000;native_ro_prepare();native_music_left=word(header+10);native_control_restore(native_music_left);cf=word(header+12);
 nhl_test_next_period();
 unsigned errors=0,fields=0;
#define CHECK(name) do{fields++;for(unsigned i=0;i<sizeof(g.name);i++)if(((uint8_t*)&g.name)[i]!=((uint8_t*)&expected.name)[i]){if(errors<12)fprintf(stderr,#name "+%u got %02x want %02x\n",i,((uint8_t*)&g.name)[i],((uint8_t*)&expected.name)[i]);errors++;}}while(0)
 CHECK(gameclock);
 CHECK(gsp);
 CHECK(PenSumLength);
 CHECK(PenSum);
 CHECK(tmPwrGoals);
 CHECK(tmPwrPlays);
 CHECK(tmPenalties);
 CHECK(tmPenmin);
 CHECK(tmATOP);
 CHECK(tmPwrPlayTime);
 CHECK(tmPPShots);
 CHECK(tmSHShots);
 CHECK(tmSHGoals);
 CHECK(tmPerShots);
 CHECK(tmPerGoals);
 CHECK(tmscore);
 CHECK(tmfowon);
 CHECK(tmline);
 CHECK(tmtouch1);
 CHECK(tmtouch2);
 CHECK(tmtouch3);
 CHECK(tmap);
 CHECK(tmgoalie);
 CHECK(tmnear);
 CHECK(tmnearpl);
 CHECK(tmchecks);
 CHECK(tmpasscomp);
 CHECK(tmpasses);
 CHECK(tmBreakaways);
 CHECK(tmBreakawayGoals);
 CHECK(tmPenShots);
 CHECK(tmPenShotGoals);
 CHECK(tmOneTimerSwings);
 CHECK(tmOneTimers);
 CHECK(tmOneTimerGoals);
 CHECK(tmflags);
 CHECK(tmtimeouts);
 CHECK(tmlcchoice);
 CHECK(tmpde);
 CHECK(tmpdst);
 CHECK(tmboxlist);
 CHECK(tmgoals);
 CHECK(tmassists);
 CHECK(tmpshots);
 CHECK(ppenmin);
 CHECK(HotColdTable);
 CHECK(goaliemode1);
 CHECK(goaliemode2);
 CHECK(defcontrol);
 CHECK(teampads);
 CHECK(c1playernum);
 CHECK(padside);
 CHECK(Xpos);
 CHECK(Ypos);
 CHECK(Xfrac);
 CHECK(Yfrac);
 CHECK(Xvel);
 CHECK(Yvel);
 CHECK(facedir);
 CHECK(facefrac);
 CHECK(pfrev);
 CHECK(SPA);
 CHECK(SPAnum);
 CHECK(SPAcnt);
 CHECK(pf2aip);
 CHECK(goalieturnwait);
 CHECK(asscur);
 CHECK(assnum);
 CHECK(nopuck);
 CHECK(nopuckb);
 CHECK(pflags);
 CHECK(pnum);
 CHECK(puckdist);
 CHECK(puckdist2);
 CHECK(playerpad);
 CHECK(gsp);CHECK(gameclock);CHECK(gmode);CHECK(lastperiod);CHECK(BA_Sktr_SCnum);CHECK(tmdata);CHECK(pfgoal);
 CHECK(PBnum);CHECK(newperiod);CHECK(sfhormode);CHECK(cursong);CHECK(streamloaded);
 CHECK(brightness);CHECK(fadein);CHECK(sflags);CHECK(Oldrow);CHECK(Hscroll);CHECK(Vscroll);CHECK(vramrow);
 CHECK(Ylist);CHECK(OOlistpos);CHECK(OOlist);CHECK(puckvx);CHECK(puckvy);CHECK(Hpos);CHECK(Vpos);CHECK(fox);CHECK(foy);CHECK(recsfx);CHECK(recsfx2);CHECK(percue);CHECK(CwdExciteLvl);
 if(g.gsp!=4){CHECK(Vcount);CHECK(OldVcount);}
 if(native_finished!=(g.gsp==4))errors++;
 printf("{\"passed\":%s,\"compared_fields\":%u,\"byte_mismatches\":%u,\"model_fault\":%u,\"away_power_play_chances\":%u}\n",(!errors&&!model_fault)?"true":"false",fields,errors,model_fault,g.tmPwrPlays[1]);
 return (errors||model_fault)?1:0;
}
