#pragma once
#include <stdint.h>
#define RAM_STACK_LO 0x1EC3
struct G {
    uint16_t r0[2];
    uint16_t r1[2];
    uint16_t SfxVelocity;
    uint8_t VoiceRotor[2];
    uint16_t crowdhold;
    uint16_t Vcount[2];
    uint32_t a0;
    uint32_t a3;
    uint16_t d0[2];
    uint16_t d2[2];
    uint16_t d7;
    uint16_t cornerdy;
    uint16_t curobj;
    uint16_t PlayersUnused[2];
    uint16_t curobjteam;
    uint16_t curobjopp[10];
    uint16_t FrameCount;
    uint16_t PadRaw1[5];
    uint16_t seed[2];
    uint8_t SoundLock[2];
    uint16_t SongPtr;
    uint16_t MusicOn;
    uint8_t TempoAcc;
    uint8_t TempoTick;
    uint16_t SoundVolume;
    uint16_t SoundFadeSpeed;
    uint8_t TrackSustain[17];
    uint8_t VoiceState[8];
    uint8_t VoiceTrack[8];
    uint8_t VoicePriority[8];
    uint16_t VoiceLength[8];
    uint16_t VoiceInst[8];
    uint16_t VoiceGain[8];
    uint16_t VoicePitch[8];
    uint16_t VoiceAge[8];
    uint16_t mesarea[16];
    uint16_t padlast1[5];
    uint16_t paddir[5];
    uint16_t padchange[5];
    uint16_t padnew1[5];
    uint16_t padchangeany;
    uint16_t sfpj;
    uint16_t pausepadidle;
    uint16_t bosgames;
    uint16_t fadein;
    uint16_t brightness;
    int16_t puckc;
    uint16_t timestep;
    uint16_t padinputdone[5];
    uint8_t PadControlObj[14];
    uint16_t fopadfirst[2];
    uint16_t padsitnext[2];
    uint16_t puckpadnext[2];
    uint16_t passpad[2];
    uint16_t goalieflags[12];
    uint16_t puckdist[16];
    uint16_t puckdist2[16];
    uint16_t puckdir[16];
    uint16_t asscur[16];
    uint16_t topgoalie;
    uint16_t botgoalie;
    uint16_t goaliestopped;
    uint16_t dumpinplayer;
    uint16_t dumpintarget;
    uint16_t passtargetx;
    uint16_t passtargety;
    uint16_t onetimerreq;
    uint16_t passwait[12];
    uint16_t lastshotspeed[2];
    uint16_t GoalieUnused;
    uint16_t goalieturnwait[16];
    uint16_t goaliedivewait[16];
    uint16_t FaceoffUnused[12];
    uint16_t benchcheer;
    uint16_t benchrounds;
    uint16_t benchtimer;
    uint16_t benchframe;
    uint16_t crowdanim[21];
    uint16_t crowdanimstep[21];
    uint16_t crowdanimtime[21];
    uint16_t replaydelay;
    uint16_t recsfx;
    uint8_t recsfxpitch[2];
    uint16_t recsfx2;
    uint16_t replaynewframe;
    uint16_t percue;
    uint16_t cursong;
    uint16_t textdirtylo;
    uint16_t textdirtyhi;
    uint16_t printm;
    uint16_t collflag;
    uint16_t impactstep;
    uint16_t velstep;
    uint16_t gravstep;
    uint16_t ThirdPBonus;
    uint16_t cheercnt;
    uint16_t cheervc;
    int16_t Hpos;
    int16_t Hscroll;
    uint16_t HmAwBonus;
    uint16_t iflags;
    uint16_t lastplayer[2];
    uint16_t lldisp;
    uint16_t OldVcount;
    uint16_t passdir;
    uint16_t passspeed;
    uint16_t passReceiverPlayerNum;
    int16_t PKBonus;
    uint16_t PPBonus;
    uint16_t printa;
    uint16_t printx;
    uint16_t printy;
    uint16_t psfirst;
    uint16_t puckcross[4];
    uint16_t Oldrow;
    uint16_t vramrow[2];
    uint16_t shotplayer;
    uint16_t sfxmutetime;
    uint16_t threat;
    int16_t Vpos;
    int16_t Vscroll;
    uint16_t wcradiusx;
    uint16_t wcradiusy;
    int16_t xc1;
    int16_t yc1;
    uint16_t yleader;
    int16_t Xpos[17];
    uint16_t Xfrac[16];
    uint16_t frame[16];
    int16_t Ypos[14];
    int16_t pucky[3];
    uint16_t Yfrac[16];
    int16_t puckz;
    int16_t shadowz;
    uint16_t puckzfrac;
    int16_t puckoldz;
    int16_t puckvz;
    uint16_t attribute[16];
    uint16_t oldframe[16];
    int16_t OldXpos[16];
    uint16_t OldXfrac[16];
    int16_t OldYpos[16];
    uint16_t OldYfrac[16];
    int16_t Xvel[14];
    int16_t puckvx[2];
    int16_t Yvel[14];
    int16_t puckvy[2];
    int16_t impactp[16];
    int16_t impact[16];
    int16_t position[16];
    uint16_t assnum[16];
    uint8_t asslist[128];
    int16_t temp1[16];
    int16_t temp2[16];
    int16_t temp3[16];
    int16_t temp4[16];
    int16_t temp5[16];
    int16_t temp2b[16];
    int16_t radiusx[16];
    int16_t radiusy[16];
    uint16_t Wallcos[16];
    uint16_t Wallsin[16];
    uint16_t SCnum[16];
    uint16_t facedir[16];
    uint16_t facefrac[16];
    uint16_t SPA[16];
    uint16_t SPAnum[16];
    uint16_t SPAcnt[16];
    uint16_t nopuck[16];
    uint16_t nopuckb[16];
    int16_t newpos[16];
    int16_t newpnum[16];
    uint16_t pflags[16];
    uint16_t pnum[16];
    uint16_t weight[16];
    uint16_t legstr[16];
    uint16_t legspd[16];
    uint16_t aioff[16];
    uint16_t aidef[16];
    uint16_t shotspd[16];
    uint16_t shotacc[16];
    uint16_t passacc[16];
    uint8_t rostnum[32];
    uint16_t spodds[16];
    uint16_t stickhand[16];
    uint16_t endurance[16];
    uint16_t aggress[16];
    uint16_t fighting[16];
    uint16_t checking[16];
    uint16_t handed[16];
    uint16_t pfgoal[16];
    uint16_t pfalock[16];
    uint16_t pfteam[16];
    uint16_t pfrev[16];
    uint16_t pf2aip[16];
    uint16_t pfnc[16];
    uint16_t Ylist[16];
    uint16_t OOlistpos[16];
    uint8_t OOlist[17];
    uint16_t gmode;
    uint16_t gmclock;
    uint16_t sflags;
    uint16_t sfhormode;
    uint16_t sflags3[34];
    int16_t PenCntDwn;
    uint16_t Penaltytimer;
    uint16_t PBnum;
    uint16_t InjCntDown;
    uint16_t penmsgtimer;
    int16_t RefCnt;
    int16_t RefStep;
    uint16_t RefPen;
    uint16_t gsp;
    uint16_t gameclock[2];
    uint16_t TempPlOffset;
    uint16_t IsBreakaway;
    uint16_t PenShotActive;
    uint16_t PenSumLength;
    uint16_t PenSum[130];
    uint16_t tmPwrGoals[2];
    uint16_t tmPwrPlays[2];
    uint16_t tmPenalties[2];
    uint16_t tmPenmin[2];
    uint16_t tmATOP[2];
    uint16_t tmPwrPlayTime[2];
    uint16_t tmPPShots[2];
    uint16_t tmSHShots[2];
    uint16_t tmSHGoals[2];
    uint16_t tmsort[2];
    uint16_t tmPerShots[10];
    uint16_t tmPerGoals[8];
    uint16_t tmscore[2];
    uint16_t tmfowon[2];
    uint16_t tmline[2];
    uint16_t tmtouch1[2];
    uint16_t tmtouch2[2];
    uint16_t tmtouch3[2];
    uint16_t tmap[2];
    uint16_t tmgoalie[2];
    uint16_t tmnear[2];
    uint16_t tmnearpl[2];
    uint16_t tmchecks[2];
    uint16_t tmpasscomp[2];
    uint16_t tmpasses[2];
    uint16_t tmBreakaways[2];
    uint16_t tmBreakawayGoals[2];
    uint16_t tmPenShots[2];
    uint16_t tmPenShotGoals[2];
    uint16_t tmOneTimerSwings[2];
    uint16_t tmOneTimers[2];
    uint16_t tmOneTimerGoals[2];
    uint16_t tmflags[2];
    uint16_t tmtimeouts[2];
    uint16_t tmlcchoice[2];
    uint16_t tmpde[52];
    uint16_t tmpdst[52];
    uint8_t tmboxlist[52];
    uint8_t tmgoals[52];
    uint8_t tmassists[52];
    uint8_t tmpshots[52];
    uint8_t ppenmin[52];
    uint16_t CwdExciteLvl;
    uint16_t CrowdLoud;
    uint16_t CurCrowdMeter;
    uint16_t CrowdPeak;
    uint16_t CrowdAvg;
    uint16_t CrowdMeterCount;
    uint16_t CrowdMeterSum[2];
    uint16_t HotColdRaised;
    uint16_t teampads[2];
    uint16_t playerpad[12];
    uint16_t c1playernum[5];
    uint16_t padside[5];
    uint16_t mp5connect;
    uint16_t mp5readdelay;
    uint8_t mp5checktimer[2];
    uint8_t mp5port1last[2];
    uint8_t mp5port2last[2];
    uint8_t mp5portchg[2];
    uint16_t mp5present;
    uint16_t InIntermission;
    uint8_t HotColdTable[624];
    uint16_t PerTimeTotal;
    uint16_t cont1team;
    uint16_t cont2team;
    uint16_t cont3team;
    uint16_t cont4team;
    uint16_t cont5team[2];
    uint16_t goaliemode1;
    uint16_t goaliemode2;
    uint16_t defcontrol[2];
    uint16_t HomeTeam;
    uint16_t VisTeam[33];
    uint16_t tmdata[2];
    uint8_t tmteam[117];
    uint16_t lcpad[2];
    uint16_t jmlvector[2];
    uint16_t gameframes[2];
    uint16_t shootoutmode;
    uint16_t shootoutstop;
    uint16_t shootoutturnover;
    uint16_t shootoutdecider;
    uint16_t onetimer;
    uint16_t breakaway;
    uint16_t BA_Sktr_SCnum;
    uint16_t BA_Skater_Offset;
    uint16_t BA_Team;
    uint16_t pspad[2];
    uint16_t psfoxsave;
    uint16_t psfoysave;
    uint16_t penshot;
    uint16_t penshotlive;
    uint16_t pstimer;
    uint16_t sopathx;
    uint16_t sopathy;
    uint16_t sopathnext;
    uint16_t sopathpoint;
    uint16_t sopathside;
    uint16_t sopathface;
    uint16_t lastperiod;
    uint16_t pmenulist;
    uint16_t pmenucount;
    uint16_t pregamepause;
    uint16_t carriedy;
    uint16_t ltplayer;
    uint16_t ltx;
    uint8_t lty[38];
    uint16_t fobox;
    uint16_t fodir1;
    uint16_t fodir2;
    uint16_t fodropx;
    uint16_t fodropy;
    uint16_t fofdata2[4];
    uint16_t fofdata[2];
    uint16_t fox;
    uint16_t foy;
    uint16_t ScoreSumbytes[301];
    uint16_t hatx[10];
    uint16_t haty[10];
    uint16_t hatz[10];
    uint16_t hatvx[10];
    uint16_t hatvy[10];
    uint16_t hatvz[10];
    uint16_t hatstep[10];
    uint16_t hattimer[10];
    uint16_t hatkind[10];
    uint16_t hattrick;
    uint16_t refwindow;
    uint16_t penmsgbox;
    uint16_t newperiod;
    uint16_t pspuckback;
    uint16_t redrawblocks;
    uint16_t OptPlayMode;
    uint16_t Optperlen;
    uint16_t OptPen;
    uint16_t OptLine;
    uint16_t OptGoalie;
    uint16_t gspotwins[8];
    uint16_t gsflags[8];
    uint16_t printfontset;
    uint16_t charofs;
    uint16_t smallfontchars;
    uint16_t faceoffvrcset;
    uint16_t refcharshor;
    uint16_t refchars[2];
    uint16_t blankchar;
    uint16_t playoffRoundIdx;
    uint16_t gamenum;
    uint16_t Crowdlevel;
    uint16_t streamsfx;
    uint16_t streamstate;
    uint16_t streamloaded;
};
extern struct G g;
#define RAM_OFF_r0 0x00000
#define RAM_OFF_Ram7E 0x00000
#define RAM_OFF_r1 0x00004
#define RAM_OFF_r2 0x00008
#define RAM_OFF_p0 0x0000C
#define RAM_OFF_p1 0x00010
#define RAM_OFF_r3 0x00014
#define RAM_OFF_r4 0x00018
#define RAM_OFF_r5 0x0001C
#define RAM_OFF_r6 0x00020
#define RAM_OFF_r7 0x00024
#define RAM_OFF_r8 0x00028
#define RAM_OFF_r9 0x0002C
#define RAM_OFF_ClipTopUnused 0x00030
#define RAM_OFF_ClipBottomUnused 0x00032
#define RAM_OFF_SoundTable 0x00034
#define RAM_OFF_NMISkip 0x00038
#define RAM_OFF_DMAQueueHead 0x0003A
#define RAM_OFF_DMAQueueTail 0x0003C
#define RAM_OFF_DMABudget 0x0003E
#define RAM_OFF_StreamSrc 0x0003E
#define RAM_OFF_MulCand 0x0003E
#define RAM_OFF_MulProd 0x00042
#define RAM_OFF_StreamLoop 0x00042
#define RAM_OFF_MulFracResult 0x00043
#define RAM_OFF_MulPlier 0x00046
#define RAM_OFF_CurTrack 0x0004A
#define RAM_OFF_CurVoice 0x0004B
#define RAM_OFF_CurTrackPtr 0x0004C
#define RAM_OFF_InstPtr 0x0004E
#define RAM_OFF_SoundBank 0x00050
#define RAM_OFF_VarLenAcc 0x00052
#define RAM_OFF_VarLenByte 0x00054
#define RAM_OFF_EventPtr 0x00056
#define RAM_OFF_EventData1 0x0005A
#define RAM_OFF_NotePitch 0x0005A
#define RAM_OFF_GainWord 0x0005A
#define RAM_OFF_DSPGain 0x0005B
#define RAM_OFF_StartGain 0x0005C
#define RAM_OFF_BendAmount 0x0005C
#define RAM_OFF_EventData2 0x0005E
#define RAM_OFF_EventCode 0x00060
#define RAM_OFF_SendPitch 0x00060
#define RAM_OFF_EventEAUnused 0x00062
#define RAM_OFF_SfxVelocity 0x00064
#define RAM_OFF_VoiceRotor 0x00066
#define RAM_OFF_StealCount 0x00068
#define RAM_OFF_HuffBitsExt 0x0006A
#define RAM_OFF_LZCopySrc 0x0006B
#define RAM_OFF_HuffBits 0x0006C
#define RAM_OFF_HuffNumber 0x0006F
#define RAM_OFF_LZOutAddr 0x0006F
#define RAM_OFF_HuffStartBits 0x00071
#define RAM_OFF_LZCmd 0x00071
#define RAM_OFF_HuffEscape 0x00073
#define RAM_OFF_LZCmdByte2 0x00073
#define RAM_OFF_HuffEscapeLen 0x00074
#define RAM_OFF_HuffCode 0x00075
#define RAM_OFF_LZCmdByte3 0x00075
#define RAM_OFF_HuffSymCount 0x00077
#define RAM_OFF_LZLenLo 0x00077
#define RAM_OFF_HuffMaxLen 0x00079
#define RAM_OFF_LZSrcIdx 0x00079
#define RAM_OFF_HuffLenIdx 0x0007B
#define RAM_OFF_LZDistance 0x0007B
#define RAM_OFF_HuffSpan 0x0007D
#define RAM_OFF_crowdhold 0x00081
#define RAM_OFF_vcount 0x00083
#define RAM_OFF_xsave 0x00087
#define RAM_OFF_a0 0x00089
#define RAM_OFF_a1 0x0008D
#define RAM_OFF_a2 0x00091
#define RAM_OFF_a3 0x00095
#define RAM_OFF_a4 0x00099
#define RAM_OFF_a5 0x0009D
#define RAM_OFF_d0 0x000A5
#define RAM_OFF_d1 0x000A9
#define RAM_OFF_d2 0x000AD
#define RAM_OFF_d3 0x000B1
#define RAM_OFF_d4 0x000B5
#define RAM_OFF_d5 0x000B9
#define RAM_OFF_d6 0x000BD
#define RAM_OFF_d7 0x000C1
#define RAM_OFF_introHookFlags 0x000C3
#define RAM_OFF_tmp0 0x000C5
#define RAM_OFF_tmp1 0x000C7
#define RAM_OFF_tmp2 0x000C9
#define RAM_OFF_tmp3 0x000CB
#define RAM_OFF_tmp4 0x000CD
#define RAM_OFF_tmp5 0x000CF
#define RAM_OFF_introPal2Src 0x000D1
#define RAM_OFF_introBG1H 0x000D5
#define RAM_OFF_introBG1V 0x000D7
#define RAM_OFF_burstspeed 0x000D7
#define RAM_OFF_cornerdy 0x000D7
#define RAM_OFF_introM7A 0x000D9
#define RAM_OFF_introM7D 0x000DB
#define RAM_OFF_mulres 0x000DD
#define RAM_OFF_curobj 0x000E4
#define RAM_OFF_PlayersUnused 0x000E6
#define RAM_OFF_curobjteam 0x000EA
#define RAM_OFF_curobjopp 0x000EC
#define RAM_OFF_DecompBuf 0x00100
#define RAM_OFF_DMAQueue 0x00100
#define RAM_OFF_DecompTab1 0x00500
#define RAM_OFF_DecompTab2 0x00600
#define RAM_OFF_HuffCount 0x00700
#define RAM_OFF_HuffOffset 0x00720
#define RAM_OFF_HuffLimit 0x00740
#define RAM_OFF_HuffLongVec 0x00760
#define RAM_OFF_IniDispShadow 0x00762
#define RAM_OFF_FrameCount 0x00764
#define RAM_OFF_OAMReady 0x00766
#define RAM_OFF_CGDMALen 0x00768
#define RAM_OFF_CGDMAColour 0x0076A
#define RAM_OFF_CGDMASrc 0x0076C
#define RAM_OFF_CGDMABank 0x0076E
#define RAM_OFF_FrameHookNext 0x00770
#define RAM_OFF_NMIHookNext 0x00773
#define RAM_OFF_JoyPad 0x00776
#define RAM_OFF_Multi5Sig 0x00781
#define RAM_OFF_FrameCountHold 0x00787
#define RAM_OFF_FrameHook 0x00789
#define RAM_OFF_NMIHook 0x0078C
#define RAM_OFF_IRQHook 0x0078F
#define RAM_OFF_seed 0x00792
#define RAM_OFF_RAMTag 0x00796
#define RAM_OFF_MapVRAM 0x0079C
#define RAM_OFF_MapScreenStep 0x0079E
#define RAM_OFF_HeapStart7E 0x007A0
#define RAM_OFF_HeapStart7F 0x007A2
#define RAM_OFF_NewHandleSlot 0x007A4
#define RAM_OFF_NewHandleSkipBank 0x007A6
#define RAM_OFF_OAMLastEnd 0x007A8
#define RAM_OFF_OAMDrawBuf 0x007AA
#define RAM_OFF_OAMShowBuf 0x007AC
#define RAM_OFF_SpritesLeft 0x007AE
#define RAM_OFF_OAMHiPtr 0x007B0
#define RAM_OFF_OAMHiShift 0x007B2
#define RAM_OFF_SpriteVRAM 0x007B4
#define RAM_OFF_SpritesReserved 0x007B6
#define RAM_OFF_SpriteBlockTiles 0x007B8
#define RAM_OFF_FrameCacheCount 0x007BA
#define RAM_OFF_OAMNext 0x007BC
#define RAM_OFF_OAMHideEnd 0x007BE
#define RAM_OFF_FrameTilesFail 0x007C0
#define RAM_OFF_CacheUseMark 0x007C2
#define RAM_OFF_DrawFrameNum 0x007C4
#define RAM_OFF_FrameByNumber 0x007C6
#define RAM_OFF_PieceX 0x007C8
#define RAM_OFF_PieceY 0x007CA
#define RAM_OFF_PieceTile 0x007CC
#define RAM_OFF_PieceSize 0x007CE
#define RAM_OFF_PieceNext 0x007D0
#define RAM_OFF_IRQVTime 0x007D2
#define RAM_OFF_IRQHTime 0x007D4
#define RAM_OFF_BG1HScroll 0x007D6
#define RAM_OFF_BG1VScroll 0x007D8
#define RAM_OFF_BG2HScroll 0x007DA
#define RAM_OFF_BG2VScroll 0x007DC
#define RAM_OFF_BG3HScroll 0x007DE
#define RAM_OFF_BG3VScroll 0x007E0
#define RAM_OFF_Mode7InUse 0x007E2
#define RAM_OFF_SoundMono 0x007E3
#define RAM_OFF_SoundLock 0x007E5
#define RAM_OFF_EchoVoices 0x007E7
#define RAM_OFF_NoiseVoices 0x007E8
#define RAM_OFF_PitchModVoices 0x007E9
#define RAM_OFF_EchoDelay 0x007EA
#define RAM_OFF_EchoVolume 0x007EB
#define RAM_OFF_EchoFeedback 0x007EC
#define RAM_OFF_SongPtr 0x007ED
#define RAM_OFF_SongUnused 0x007EF
#define RAM_OFF_MusicPause 0x007F1
#define RAM_OFF_MusicOn 0x007F3
#define RAM_OFF_TempoAcc 0x007F5
#define RAM_OFF_TempoTick 0x007F6
#define RAM_OFF_SoundVolume 0x007F7
#define RAM_OFF_SoundFadeSpeed 0x007F9
#define RAM_OFF_InstVolL 0x007FB
#define RAM_OFF_VoiceVolL 0x007FC
#define RAM_OFF_InstVolR 0x007FD
#define RAM_OFF_VoiceVolR 0x007FE
#define RAM_OFF_CurTrackOfs 0x007FF
#define RAM_OFF_VoiceOfs 0x00800
#define RAM_OFF_TrackCount 0x00801
#define RAM_OFF_MusicDuck 0x00802
#define RAM_OFF_TrackPtr 0x00804
#define RAM_OFF_TrackLoop 0x00826
#define RAM_OFF_TrackWait 0x00848
#define RAM_OFF_TrackInst 0x0086A
#define RAM_OFF_TrackBend 0x0088C
#define RAM_OFF_TrackBendRange 0x0089D
#define RAM_OFF_TrackVolL 0x008AE
#define RAM_OFF_TrackVolR 0x008BF
#define RAM_OFF_TrackSustain 0x008D0
#define RAM_OFF_TrackUnused 0x008E1
#define RAM_OFF_VoiceState 0x008F2
#define RAM_OFF_VoiceTrack 0x008FA
#define RAM_OFF_VoiceVelocity 0x00902
#define RAM_OFF_VoiceNote 0x0090A
#define RAM_OFF_VoicePriority 0x00912
#define RAM_OFF_VoiceLength 0x0091A
#define RAM_OFF_VoiceInst 0x0092A
#define RAM_OFF_VoiceGain 0x0093A
#define RAM_OFF_VoicePitch 0x0094A
#define RAM_OFF_VoiceBasePitch 0x0095A
#define RAM_OFF_VoiceAge 0x0096A
#define RAM_OFF_VoiceVibCount 0x0097A
#define RAM_OFF_VoiceVibOfs 0x0098A
#define RAM_OFF_VoiceVibRate 0x0099A
#define RAM_OFF_VoiceVibRateFrac 0x009AA
#define RAM_OFF_VoiceVibDepth 0x009BA
#define RAM_OFF_VoiceVibDepthFrac 0x009CA
#define RAM_OFF_VoiceVibSpeed 0x009DA
#define RAM_OFF_VoiceVibSpeedFrac 0x009EA
#define RAM_OFF_VoiceVibDir 0x009FA
#define RAM_OFF_RemapOut 0x00A0A
#define RAM_OFF_mesarea 0x00A2A
#define RAM_OFF_PWCharStr 0x00A4A
#define RAM_OFF_PushWidthBuf 0x00A8E
#define RAM_OFF_gamefps 0x00A98
#define RAM_OFF_padlast 0x00A9A
#define RAM_OFF_paddir 0x00AA4
#define RAM_OFF_padchange 0x00AAE
#define RAM_OFF_padnew 0x00AB8
#define RAM_OFF_padchangeany 0x00AC2
#define RAM_OFF_repeatdelay 0x00AC4
#define RAM_OFF_pausepad 0x00AC6
#define RAM_OFF_pausepadidle 0x00AC8
#define RAM_OFF_mp5padsig 0x00ACA
#define RAM_OFF_bosgames 0x00ACF
#define RAM_OFF_fadestep 0x00AD1
#define RAM_OFF_brightness 0x00AD3
#define RAM_OFF_WinBits 0x00AD5
#define RAM_OFF_mp5readall 0x00AD7
#define RAM_OFF_puckc 0x00AD9
#define RAM_OFF_timestep 0x00ADB
#define RAM_OFF_padinputdone 0x00ADD
#define RAM_OFF_PadControlObj 0x00AE7
#define RAM_OFF_fopadfirst 0x00AF5
#define RAM_OFF_padsitnext 0x00AF9
#define RAM_OFF_puckpadnext 0x00AFD
#define RAM_OFF_passpad 0x00B01
#define RAM_OFF_goalieflags 0x00B05
#define RAM_OFF_puckdist 0x00B1D
#define RAM_OFF_puckdist2 0x00B3D
#define RAM_OFF_puckdir 0x00B5D
#define RAM_OFF_asscur 0x00B7D
#define RAM_OFF_topgoalie 0x00B9D
#define RAM_OFF_botgoalie 0x00B9F
#define RAM_OFF_goaliestopped 0x00BA1
#define RAM_OFF_dumpinplayer 0x00BA3
#define RAM_OFF_dumpintarget 0x00BA5
#define RAM_OFF_passtargetx 0x00BA7
#define RAM_OFF_passtargety 0x00BA9
#define RAM_OFF_onetimerreq 0x00BAB
#define RAM_OFF_passwait 0x00BAD
#define RAM_OFF_lastshotspeed 0x00BC5
#define RAM_OFF_GoalieUnused 0x00BC9
#define RAM_OFF_goalieturnwait 0x00BCB
#define RAM_OFF_TitleWH1 0x00BCB
#define RAM_OFF_TitleWH3 0x00BCD
#define RAM_OFF_TitleWH3Low 0x00BCF
#define RAM_OFF_TitleBGMode 0x00BD1
#define RAM_OFF_TitleM7TM 0x00BD3
#define RAM_OFF_TitleTeamIdx 0x00BD5
#define RAM_OFF_CreditStep 0x00BD9
#define RAM_OFF_CreditTime 0x00BDB
#define RAM_OFF_CreditTitleIdx 0x00BDD
#define RAM_OFF_CreditTitleY 0x00BDF
#define RAM_OFF_CreditNameIdx 0x00BE1
#define RAM_OFF_CreditNameY 0x00BE3
#define RAM_OFF_LogoSrcOfs 0x00BE5
#define RAM_OFF_LogoDstOfs 0x00BE7
#define RAM_OFF_titleskip 0x00BE9
#define RAM_OFF_goaliedivewait 0x00BEB
#define RAM_OFF_TitleSkipMask 0x00BEB
#define RAM_OFF_LogoPalBits 0x00BED
#define RAM_OFF_TitlePathPos 0x00BEF
#define RAM_OFF_TitlePathFrac 0x00BF1
#define RAM_OFF_TitleM7X 0x00BF3
#define RAM_OFF_TitleM7Y 0x00BF5
#define RAM_OFF_TitleM7HOfs 0x00BF7
#define RAM_OFF_TitleM7VOfs 0x00BF9
#define RAM_OFF_TitleM7Scale 0x00BFB
#define RAM_OFF_TitlePathFlip 0x00BFD
#define RAM_OFF_TitleLogoFlags 0x00BFF
#define RAM_OFF_FaceoffUnused 0x00C0B
#define RAM_OFF_benchcheer 0x00C23
#define RAM_OFF_benchrounds 0x00C25
#define RAM_OFF_benchtimer 0x00C27
#define RAM_OFF_benchframe 0x00C29
#define RAM_OFF_crowdanim 0x00C2B
#define RAM_OFF_crowdanimstep 0x00C55
#define RAM_OFF_crowdanimtime 0x00C7F
#define RAM_OFF_replaydelay 0x00CA9
#define RAM_OFF_replaylock 0x00CAB
#define RAM_OFF_recsfx 0x00CAD
#define RAM_OFF_recsfxpitch 0x00CAF
#define RAM_OFF_recsfxvol 0x00CB1
#define RAM_OFF_recsfx2 0x00CB3
#define RAM_OFF_recsfxpitch2 0x00CB5
#define RAM_OFF_recsfxvol2 0x00CB7
#define RAM_OFF_replaynewframe 0x00CB9
#define RAM_OFF_replaymusic 0x00CBB
#define RAM_OFF_replayHpos 0x00CBD
#define RAM_OFF_replayVpos 0x00CBF
#define RAM_OFF_percue 0x00CC1
#define RAM_OFF_cursong 0x00CC3
#define RAM_OFF_sprhflip 0x00CC5
#define RAM_OFF_reloadtime 0x00CC7
#define RAM_OFF_sprattr 0x00CC9
#define RAM_OFF_sprpriority 0x00CCB
#define RAM_OFF_sprframe 0x00CCD
#define RAM_OFF_sprx 0x00CCF
#define RAM_OFF_spry 0x00CD1
#define RAM_OFF_sprvflip 0x00CD3
#define RAM_OFF_textdirtylo 0x00CD5
#define RAM_OFF_textdirtyhi 0x00CD7
#define RAM_OFF_printm 0x00CD9
#define RAM_OFF_collflag 0x00CDB
#define RAM_OFF_impactstep 0x00CDD
#define RAM_OFF_velstep 0x00CDF
#define RAM_OFF_gravstep 0x00CE1
#define RAM_OFF_pausetimer 0x00CE3
#define RAM_OFF_ThirdPBonus 0x00CE5
#define RAM_OFF_cheercnt 0x00CE7
#define RAM_OFF_cheervc 0x00CE9
#define RAM_OFF_Hpos 0x00CEB
#define RAM_OFF_Hscroll 0x00CED
#define RAM_OFF_HmAwBonus 0x00CEF
#define RAM_OFF_iflags 0x00CF1
#define RAM_OFF_lastplayer 0x00CF3
#define RAM_OFF_lldisp 0x00CF7
#define RAM_OFF_nibblebuffer 0x00CF9
#define RAM_OFF_oldvcount 0x00D01
#define RAM_OFF_passdir 0x00D03
#define RAM_OFF_passspeed 0x00D05
#define RAM_OFF_passReceiverPlayerNum 0x00D07
#define RAM_OFF_PKBonus 0x00D09
#define RAM_OFF_PPBonus 0x00D0B
#define RAM_OFF_printa 0x00D0D
#define RAM_OFF_printx 0x00D0F
#define RAM_OFF_printy 0x00D11
#define RAM_OFF_psfirst 0x00D13
#define RAM_OFF_psitem 0x00D15
#define RAM_OFF_puckcross 0x00D17
#define RAM_OFF_ReplayBufferPtr 0x00D1F
#define RAM_OFF_Oldrow 0x00D23
#define RAM_OFF_vramrow 0x00D25
#define RAM_OFF_shotplayer 0x00D29
#define RAM_OFF_sfxmutetime 0x00D2B
#define RAM_OFF_threat 0x00D2D
#define RAM_OFF_demoflag 0x00D2F
#define RAM_OFF_TickerNum 0x00D31
#define RAM_OFF_tickervc 0x00D33
#define RAM_OFF_lastframevc 0x00D35
#define RAM_OFF_Vpos 0x00D37
#define RAM_OFF_Vscroll 0x00D39
#define RAM_OFF_wcradiusx 0x00D3B
#define RAM_OFF_wcradiusy 0x00D3D
#define RAM_OFF_PlayerScrollCtr 0x00D3F
#define RAM_OFF_screentimer 0x00D41
#define RAM_OFF_SelectedPlayerIdx 0x00D43
#define RAM_OFF_ScoutingReportTimer 0x00D45
#define RAM_OFF_DispAttribCtr 0x00D47
#define RAM_OFF_VertLineScrolling 0x00D49
#define RAM_OFF_xc1 0x00D4B
#define RAM_OFF_yc1 0x00D4D
#define RAM_OFF_yleader 0x00D4F
#define RAM_OFF_vcountmark 0x00D51
#define RAM_OFF_Xpos 0x00D55
#define RAM_OFF_Xfrac 0x00D77
#define RAM_OFF_frame 0x00D97
#define RAM_OFF_Ypos 0x00DB7
#define RAM_OFF_pucky 0x00DD3
#define RAM_OFF_Yfrac 0x00DD9
#define RAM_OFF_puckz 0x00DF9
#define RAM_OFF_shadowz 0x00DFB
#define RAM_OFF_puckzfrac 0x00DFD
#define RAM_OFF_puckoldz 0x00DFF
#define RAM_OFF_puckvz 0x00E01
#define RAM_OFF_attribute 0x00E03
#define RAM_OFF_oldframe 0x00E23
#define RAM_OFF_OldXpos 0x00E43
#define RAM_OFF_OldXfrac 0x00E63
#define RAM_OFF_OldYpos 0x00E83
#define RAM_OFF_OldYfrac 0x00EA3
#define RAM_OFF_Xvel 0x00EC3
#define RAM_OFF_puckvx 0x00EDF
#define RAM_OFF_Yvel 0x00EE3
#define RAM_OFF_puckvy 0x00EFF
#define RAM_OFF_impactp 0x00F03
#define RAM_OFF_impact 0x00F23
#define RAM_OFF_position 0x00F43
#define RAM_OFF_assnum 0x00F63
#define RAM_OFF_asslist 0x00F83
#define RAM_OFF_temp1 0x01003
#define RAM_OFF_temp2 0x01023
#define RAM_OFF_temp3 0x01043
#define RAM_OFF_temp4 0x01063
#define RAM_OFF_temp5 0x01083
#define RAM_OFF_temp2b 0x010A3
#define RAM_OFF_radiusx 0x010C3
#define RAM_OFF_radiusy 0x010E3
#define RAM_OFF_Wallcos 0x01103
#define RAM_OFF_Wallsin 0x01123
#define RAM_OFF_SCnum 0x01143
#define RAM_OFF_facedir 0x01163
#define RAM_OFF_facefrac 0x01183
#define RAM_OFF_SPA 0x011A3
#define RAM_OFF_SPAnum 0x011C3
#define RAM_OFF_SPAcnt 0x011E3
#define RAM_OFF_nopuck 0x01203
#define RAM_OFF_nopuckb 0x01223
#define RAM_OFF_newpos 0x01243
#define RAM_OFF_newpnum 0x01263
#define RAM_OFF_pflags 0x01283
#define RAM_OFF_pnum 0x012A3
#define RAM_OFF_weight 0x012C3
#define RAM_OFF_legstr 0x012E3
#define RAM_OFF_legspd 0x01303
#define RAM_OFF_aioff 0x01323
#define RAM_OFF_aidef 0x01343
#define RAM_OFF_shotspd 0x01363
#define RAM_OFF_shotacc 0x01383
#define RAM_OFF_passacc 0x013A3
#define RAM_OFF_rostnum 0x013C3
#define RAM_OFF_spodds 0x013E3
#define RAM_OFF_stickhand 0x01403
#define RAM_OFF_endurance 0x01423
#define RAM_OFF_aggress 0x01443
#define RAM_OFF_fighting 0x01463
#define RAM_OFF_checking 0x01483
#define RAM_OFF_handed 0x014A3
#define RAM_OFF_pfgoal 0x014C3
#define RAM_OFF_pfalock 0x014E3
#define RAM_OFF_pfteam 0x01503
#define RAM_OFF_pfrev 0x01523
#define RAM_OFF_pf2aip 0x01543
#define RAM_OFF_pfnc 0x01563
#define RAM_OFF_Ylist 0x01583
#define RAM_OFF_OOlistpos 0x015A3
#define RAM_OFF_OOlist 0x015C3
#define RAM_OFF_gmode 0x015D4
#define RAM_OFF_gmclock 0x015D6
#define RAM_OFF_sflags 0x015D8
#define RAM_OFF_sfhormode 0x015DA
#define RAM_OFF_sflags3 0x015DC
#define RAM_OFF_Pencntdwn 0x01620
#define RAM_OFF_pentimer 0x01622
#define RAM_OFF_PBnum 0x01624
#define RAM_OFF_InjCntDown 0x01626
#define RAM_OFF_penmsgtimer 0x01628
#define RAM_OFF_RefCnt 0x0162A
#define RAM_OFF_RefStep 0x0162C
#define RAM_OFF_RefPen 0x0162E
#define RAM_OFF_gsp 0x01630
#define RAM_OFF_gameclock 0x01632
#define RAM_OFF_TempPlOffset 0x01636
#define RAM_OFF_IsBreakaway 0x01638
#define RAM_OFF_PenShotActive 0x0163A
#define RAM_OFF_PenSumLength 0x0163C
#define RAM_OFF_PenSum 0x0163E
#define RAM_OFF_tmPwrGoals 0x01742
#define RAM_OFF_tmPwrPlays 0x01746
#define RAM_OFF_tmPenalties 0x0174A
#define RAM_OFF_tmPenmin 0x0174E
#define RAM_OFF_tmATOP 0x01752
#define RAM_OFF_tmPwrPlayTime 0x01756
#define RAM_OFF_tmPPShots 0x0175A
#define RAM_OFF_tmSHShots 0x0175E
#define RAM_OFF_tmSHGoals 0x01762
#define RAM_OFF_tmsort 0x01766
#define RAM_OFF_tmPerShots 0x0176A
#define RAM_OFF_tmPerGoals 0x0177E
#define RAM_OFF_tmscore 0x0178E
#define RAM_OFF_tmfowon 0x01792
#define RAM_OFF_tmline 0x01796
#define RAM_OFF_tmtouch1 0x0179A
#define RAM_OFF_tmtouch2 0x0179E
#define RAM_OFF_tmtouch3 0x017A2
#define RAM_OFF_tmap 0x017A6
#define RAM_OFF_tmgoalie 0x017AA
#define RAM_OFF_tmnear 0x017AE
#define RAM_OFF_tmnearpl 0x017B2
#define RAM_OFF_tmchecks 0x017B6
#define RAM_OFF_tmpasscomp 0x017BA
#define RAM_OFF_tmpassatt 0x017BE
#define RAM_OFF_tmBreakaways 0x017C2
#define RAM_OFF_tmBreakawayGoals 0x017C6
#define RAM_OFF_tmPenShots 0x017CA
#define RAM_OFF_tmPenShotGoals 0x017CE
#define RAM_OFF_tmOneTimerSwings 0x017D2
#define RAM_OFF_tmOneTimers 0x017D6
#define RAM_OFF_tmOneTimerGoals 0x017DA
#define RAM_OFF_tmflags 0x017DE
#define RAM_OFF_tmtimeouts 0x017E2
#define RAM_OFF_tmlcchoice 0x017E6
#define RAM_OFF_tmpde 0x017EA
#define RAM_OFF_tmpdst 0x01852
#define RAM_OFF_tmboxlist 0x018BA
#define RAM_OFF_tmgoals 0x018EE
#define RAM_OFF_tmassists 0x01922
#define RAM_OFF_tmpshots 0x01956
#define RAM_OFF_ppenmin 0x0198A
#define RAM_OFF_CwdExciteLvl 0x019BE
#define RAM_OFF_CrowdLoud 0x019C0
#define RAM_OFF_CurCrowdMeter 0x019C2
#define RAM_OFF_CrowdPeak 0x019C4
#define RAM_OFF_CrowdAvg 0x019C6
#define RAM_OFF_CrowdMeterCount 0x019C8
#define RAM_OFF_CrowdMeterSum 0x019CA
#define RAM_OFF_HotColdRaised 0x019CE
#define RAM_OFF_teampads 0x019D0
#define RAM_OFF_playerpad 0x019D4
#define RAM_OFF_c1playernum 0x019EC
#define RAM_OFF_padside 0x019F6
#define RAM_OFF_mp5connect 0x01A00
#define RAM_OFF_mp5readdelay 0x01A02
#define RAM_OFF_mp5checktimer 0x01A04
#define RAM_OFF_mp5port1last 0x01A06
#define RAM_OFF_mp5port2last 0x01A08
#define RAM_OFF_mp5portchg 0x01A0A
#define RAM_OFF_mp5present 0x01A0C
#define RAM_OFF_mp5warning 0x01A0E
#define RAM_OFF_InIntermission 0x01A10
#define RAM_OFF_HotColdTable 0x01A12
#define RAM_OFF_PerTimeTotal 0x01C82
#define RAM_OFF_cont1team 0x01C84
#define RAM_OFF_cont2team 0x01C86
#define RAM_OFF_cont3team 0x01C88
#define RAM_OFF_cont4team 0x01C8A
#define RAM_OFF_cont5team 0x01C8C
#define RAM_OFF_goaliemode1 0x01C90
#define RAM_OFF_goaliemode2 0x01C92
#define RAM_OFF_defcontrol 0x01C94
#define RAM_OFF_HomeTeam 0x01C98
#define RAM_OFF_VisTeam 0x01C9A
#define RAM_OFF_tmdata 0x01CDC
#define RAM_OFF_tmteam 0x01CE0
#define RAM_OFF_lcpad 0x01D55
#define RAM_OFF_jmlvector 0x01D59
#define RAM_OFF_asv 0x01D5E
#define RAM_OFF_PauseUnused 0x01D60
#define RAM_OFF_sndbank 0x01D68
#define RAM_OFF_gameframes 0x01D6D
#define RAM_OFF_homeshooters 0x01D71
#define RAM_OFF_awayshooters 0x01D79
#define RAM_OFF_shootoutmode 0x01D81
#define RAM_OFF_shootoutstop 0x01D83
#define RAM_OFF_shootoutround 0x01D85
#define RAM_OFF_shootoutturnover 0x01D87
#define RAM_OFF_shootoutdecider 0x01D89
#define RAM_OFF_linecursor 0x01D8B
#define RAM_OFF_lineplayer 0x01D8F
#define RAM_OFF_lineswap 0x01D93
#define RAM_OFF_linemenuitem 0x01D97
#define RAM_OFF_curplayer 0x01D9B
#define RAM_OFF_lineslots 0x01D9F
#define RAM_OFF_listcount 0x01DA3
#define RAM_OFF_picktop 0x01DA7
#define RAM_OFF_pickfirst 0x01DAB
#define RAM_OFF_pickrows 0x01DAF
#define RAM_OFF_curitem 0x01DB9
#define RAM_OFF_listtop 0x01DBD
#define RAM_OFF_listend 0x01DC1
#define RAM_OFF_listrows 0x01DC5
#define RAM_OFF_statstemp 0x01DC9
#define RAM_OFF_scrollirqdone 0x01DCD
#define RAM_OFF_crowdmeterlit 0x01DD1
#define RAM_OFF_otherskip 0x01DE9
#define RAM_OFF_irqline1 0x01DED
#define RAM_OFF_irqline2 0x01DEF
#define RAM_OFF_irqline3 0x01DF1
#define RAM_OFF_irqvscroll1 0x01DF3
#define RAM_OFF_irqvscroll2 0x01DF5
#define RAM_OFF_irqvscroll3 0x01DF7
#define RAM_OFF_statcolumn 0x01DF9
#define RAM_OFF_statsorder 0x01DFB
#define RAM_OFF_statpenrows 0x01E15
#define RAM_OFF_letterx 0x01E17
#define RAM_OFF_lettery 0x01E1B
#define RAM_OFF_otgoalscorer 0x01E1F
#define RAM_OFF_starplayerend 0x01E21
#define RAM_OFF_stargoalieend 0x01E23
#define RAM_OFF_starswapplayer 0x01E25
#define RAM_OFF_starswapscore 0x01E27
#define RAM_OFF_star1 0x01E2B
#define RAM_OFF_star2 0x01E2D
#define RAM_OFF_star3 0x01E2F
#define RAM_OFF_star1score 0x01E31
#define RAM_OFF_star2score 0x01E35
#define RAM_OFF_star3score 0x01E39
#define RAM_OFF_matchuptimer 0x01E3D
#define RAM_OFF_matchuphold 0x01E3F
#define RAM_OFF_hotterteam 0x01E41
#define RAM_OFF_hotextreme 0x01E43
#define RAM_OFF_hotcoldsum 0x01E45
#define RAM_OFF_hotplayer1 0x01E49
#define RAM_OFF_hotplayer2 0x01E4D
#define RAM_OFF_hotplayer3 0x01E51
#define RAM_OFF_coldplayer1 0x01E55
#define RAM_OFF_coldplayer2 0x01E59
#define RAM_OFF_coldplayer3 0x01E5D
#define RAM_OFF_hotvalue1 0x01E61
#define RAM_OFF_hotvalue2 0x01E65
#define RAM_OFF_hotvalue3 0x01E69
#define RAM_OFF_coldvalue1 0x01E6D
#define RAM_OFF_coldvalue2 0x01E71
#define RAM_OFF_coldvalue3 0x01E75
#define RAM_OFF_strengths 0x01E79
#define RAM_OFF_cardframechars 0x01E85
#define RAM_OFF_picattr 0x01E87
#define RAM_OFF_onetimer 0x01E89
#define RAM_OFF_breakaway 0x01E8B
#define RAM_OFF_BA_Sktr_SCnum 0x01E8D
#define RAM_OFF_BA_Skater_Offset 0x01E8F
#define RAM_OFF_BA_Team 0x01E91
#define RAM_OFF_pspad 0x01E93
#define RAM_OFF_psfoxsave 0x01E97
#define RAM_OFF_psfoysave 0x01E99
#define RAM_OFF_penshot 0x01E9B
#define RAM_OFF_penshotlive 0x01E9D
#define RAM_OFF_pstimer 0x01E9F
#define RAM_OFF_sopathx 0x01EA1
#define RAM_OFF_sopathy 0x01EA3
#define RAM_OFF_sopathnext 0x01EA5
#define RAM_OFF_sopathpoint 0x01EA7
#define RAM_OFF_sopathside 0x01EA9
#define RAM_OFF_sopathface 0x01EAB
#define RAM_OFF_lastperiod 0x01EAD
#define RAM_OFF_teamtaken 0x01EAF
#define RAM_OFF_teambit 0x01EB3
#define RAM_OFF_pmenulist 0x01EB7
#define RAM_OFF_pmenucount 0x01EB9
#define RAM_OFF_pregamepause 0x01EBB
#define RAM_OFF_RAMTag2 0x01EBD
#define RAM_OFF_HandleTable 0x02000
#define RAM_OFF_FrameCacheAddr 0x02540
#define RAM_OFF_FrameCacheBank 0x02640
#define RAM_OFF_FrameCacheOf 0x02740
#define RAM_OFF_FrameCacheNum 0x02B40
#define RAM_OFF_FrameCacheAlloc 0x02C40
#define RAM_OFF_FrameCacheUse 0x02D40
#define RAM_OFF_FrameCacheTile 0x02E40
#define RAM_OFF_BlockRuns 0x02F40
#define RAM_OFF_BlockRunPrev 0x02FB9
#define RAM_OFF_TileRuns 0x03032
#define RAM_OFF_TileRunPrev 0x03093
#define RAM_OFF_carriedy 0x030F4
#define RAM_OFF_ltplayer 0x030F6
#define RAM_OFF_ltx 0x030F8
#define RAM_OFF_lty 0x030FA
#define RAM_OFF_fobox 0x03120
#define RAM_OFF_fodir1 0x03122
#define RAM_OFF_fodir2 0x03124
#define RAM_OFF_fodropx 0x03126
#define RAM_OFF_fodropy 0x03128
#define RAM_OFF_fofdata2 0x0312A
#define RAM_OFF_fofdata 0x03132
#define RAM_OFF_fox 0x03136
#define RAM_OFF_foy 0x03138
#define RAM_OFF_ScoreSumbytes 0x0313A
#define RAM_OFF_hatx 0x03394
#define RAM_OFF_haty 0x033A8
#define RAM_OFF_hatz 0x033BC
#define RAM_OFF_hatvx 0x033D0
#define RAM_OFF_hatvy 0x033E4
#define RAM_OFF_hatvz 0x033F8
#define RAM_OFF_hatstep 0x0340C
#define RAM_OFF_hattimer 0x03420
#define RAM_OFF_hatkind 0x03434
#define RAM_OFF_hattrick 0x03448
#define RAM_OFF_refwindow 0x0344A
#define RAM_OFF_penmsgbox 0x0344C
#define RAM_OFF_newperiod 0x0344E
#define RAM_OFF_pspuckback 0x03450
#define RAM_OFF_setuphome 0x03452
#define RAM_OFF_setupvis 0x03454
#define RAM_OFF_teamschanged 0x03456
#define RAM_OFF_cardtimer 0x03458
#define RAM_OFF_matchuphome 0x0345A
#define RAM_OFF_matchupvis 0x0345C
#define RAM_OFF_setupmatchup 0x0345E
#define RAM_OFF_redrawblocks 0x03460
#define RAM_OFF_horblocks 0x03462
#define RAM_OFF_cardblock 0x03464
#define RAM_OFF_bigtextchar 0x03466
#define RAM_OFF_drawlinesback 0x03468
#define RAM_OFF_pausesubmenu 0x0346A
#define RAM_OFF_phototeams 0x0346C
#define RAM_OFF_homepicaddr 0x03470
#define RAM_OFF_vispicaddr 0x03472
#define RAM_OFF_matchupphotos 0x03474
#define RAM_OFF_pausemenuon 0x03476
#define RAM_OFF_playerstatson 0x03478
#define RAM_OFF_gamesstarted 0x0347A
#define RAM_OFF_OptPlayMode 0x034BC
#define RAM_OFF_OptTeam1 0x034BE
#define RAM_OFF_OptTeam2 0x034C0
#define RAM_OFF_OptPerlen 0x034C2
#define RAM_OFF_OptPen 0x034C4
#define RAM_OFF_OptLine 0x034C6
#define RAM_OFF_OptGoalie 0x034C8
#define RAM_OFF_OptPlayers 0x034CA
#define RAM_OFF_notdemo 0x034CC
#define RAM_OFF_pojoy 0x034CE
#define RAM_OFF_postarts 0x034D0
#define RAM_OFF_potree 0x034D2
#define RAM_OFF_potreeteam 0x034F2
#define RAM_OFF_PassWord 0x034F4
#define RAM_OFF_passbits 0x03508
#define RAM_OFF_tpassbits 0x03518
#define RAM_OFF_gst1 0x03528
#define RAM_OFF_gst2 0x03538
#define RAM_OFF_gspotwins 0x03548
#define RAM_OFF_gspobwins 0x03558
#define RAM_OFF_gsper 0x03568
#define RAM_OFF_gss1 0x03578
#define RAM_OFF_gss2 0x03588
#define RAM_OFF_gsflags 0x03598
#define RAM_OFF_printfontset 0x035A8
#define RAM_OFF_charofs 0x035AA
#define RAM_OFF_charofs2 0x035AC
#define RAM_OFF_BigFontChars 0x035AE
#define RAM_OFF_EASNcset 0x035B0
#define RAM_OFF_cardbackchars 0x035B2
#define RAM_OFF_backchars 0x035B4
#define RAM_OFF_smallfontchars 0x035B6
#define RAM_OFF_centericechars 0x035B8
#define RAM_OFF_faceoffvrcset 0x035BA
#define RAM_OFF_Framercset 0x035BC
#define RAM_OFF_ninetilechars 0x035BE
#define RAM_OFF_outlinechars 0x035C0
#define RAM_OFF_ExtraChars 0x035C2
#define RAM_OFF_nextfreechar 0x035C4
#define RAM_OFF_cupchars 0x035C6
#define RAM_OFF_refcharshor 0x035C8
#define RAM_OFF_refchars 0x035CA
#define RAM_OFF_scorechars 0x035CE
#define RAM_OFF_blankchar 0x035D0
#define RAM_OFF_picchars 0x035D2
#define RAM_OFF_playoffRoundIdx 0x035D4
#define RAM_OFF_gamenum 0x035D6
#define RAM_OFF_vcountfrac 0x035D8
#define RAM_OFF_vcountstep 0x035DA
#define RAM_OFF_tickerstart 0x035DC
#define RAM_OFF_Crowdlevel 0x035E0
#define RAM_OFF_SPCStreamLeft 0x035E2
#define RAM_OFF_streamsfx 0x035E6
#define RAM_OFF_streamstate 0x035E8
#define RAM_OFF_streamloaded 0x035EA
#define RAM_OFF_SPCStreamPtr 0x035EC
#define RAM_OFF_replaypanel 0x035F0
#define RAM_OFF_usehotcold 0x035F2
#define RAM_OFF_palbuffer 0x035F4
#define RAM_OFF_textmap 0x037F4
#define RAM_OFF_textmap2 0x03FF4
#define RAM_OFF_hlsavebuf 0x047F4
#define RAM_OFF_bigtextbuf 0x04EF4
#define RAM_OFF_screenmap 0x0A670
#define RAM_OFF_screenmap2 0x0C676
#define RAM_OFF_ReplayBufferEnd 0x0E676
#define RAM_OFF_OAMHiMasks 0x0E67C
#define RAM_OFF_titleteams 0x0F000
#define RAM_OFF_Ram7F 0x10000
#define RAM_OFF_introbuf 0x14000
#define RAM_OFF_brackettiles 0x16700
#define RAM_OFF_colourbuf 0x17500
#define RAM_OFF_logoboxmap 0x17700
#define RAM_OFF_picboxmap 0x17780
#define RAM_OFF_titlescale 0x18000
#define RAM_OFF_introchars 0x18010
#define RAM_OFF_titlexofs 0x18A00
#define RAM_OFF_titleyscroll 0x19400
#define RAM_OFF_titlelogobuf 0x1A000
