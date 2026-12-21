/* Start a combination node, a weapon action, a bare-handed attack or a
 * special move in the production simulation and report when its own cast
 * cue is requested.
 * Usage: test_samsho4_cues combo|weapon|bare|system|dash|victory <fighter> <index>
 *        test_samsho4_cues impact <fighter> <bare attack>: land the attack
 *        on a standing opponent and report each impact cue it requests.
 *        test_samsho4_cues art|direct <fighter> <global art or direct special index> */
#include "../fifo_display/game.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef SS4_EXTENDED_CUES
#error The extended cues must be active in this build.
#endif
static unsigned seen;
static void watch(int t){
    if(game_sfx[0]==SS4_SOUND_ACTION_CAST0&&(game.pending_special[0]>>7)==0)
        printf("%s[%d,%u]",seen++?",":"",t,game.pending_special[0]&127);
    game_sfx[0]=game_sfx[1]=0;game.pending_special[0]=game.pending_special[1]=0;
}
/* The attacker's impact cues, requested on the victim's lane. */
static void impacts(int t){
    if(game_sfx[1]==SS4_SOUND_ACTION_HIT0+1&&(game.pending_special[1]>>7)==0)
        printf("%s[%d,%u]",seen++?",":"",t,game.pending_special[1]&127);
    game_sfx[0]=game_sfx[1]=0;game.pending_special[0]=game.pending_special[1]=0;
}
int main(int argc,char **argv){
    if(argc!=4)return 2;
    unsigned id=atoi(argv[2]),index=atoi(argv[3]);
    if(!strcmp(argv[1],"impact")){
        game_player=id;game_opponent=(id+1)%13;GameReset();game_prefight=0;
        game.fighter[0].x=150;game.fighter[1].x=168;game.fighter[0].face=0;game.fighter[1].face=1;
        Ss4State(0,G_IDLE,SS4_IDLE);Ss4State(1,G_IDLE,SS4_IDLE);
        for(unsigned n=0;n<4;n++)GameStep(0,0);
        game.dizzy_threshold[0]|=SS4_UNARMED;
        uint8_t crouch=index>=8,move=index&3;
        uint8_t state=move==3?(crouch?G_CROUCH_KICK:G_KICK):(crouch?G_CROUCH_PUNCH:G_PUNCH);
        Ss4StartAttack(0,index,state,SS4_ATTACK+index);
        printf("{\"hp\":%u,\"impacts\":[",game.fighter[1].hp);
        impacts(-1);
        for(int t=0;t<120;t++){game.fighter[1].hp=G_MAX_HP;GameStep(0,0);impacts(t);}
        puts("]}");
        return 0;
    }
    game_player=id;game_opponent=(id+1)%13;GameReset();game_prefight=0;
    game.fighter[0].x=100;game.fighter[1].x=260;game.fighter[0].face=0;game.fighter[1].face=1;
    Ss4State(0,G_IDLE,SS4_IDLE);Ss4State(1,G_IDLE,SS4_IDLE);
    for(unsigned n=0;n<4;n++)GameStep(0,0);
    game_sfx[0]=game_sfx[1]=0;game.pending_special[0]=game.pending_special[1]=0;
    const uint8_t *row;
    const char *mode=argv[1];
    if(!strcmp(mode,"combo")){
        uint8_t clip;Ss4ComboRead(0,index*SS4_COMBO_NODE_BYTES,&clip,1);
        if(clip==255){puts("null");return 0;}
        Ss4ComboBegin(0,index);row=ss4_combo_sound[id][index];
    }else if(!strcmp(mode,"weapon")){
        if(BYTE(ss4_weapon_clips[id][index])==255){puts("null");return 0;}
        Ss4WeaponBegin(0,index);row=ss4_weapon_sound[id][index];
#ifdef SS4_ART_CUES
    }else if(!strcmp(mode,"art")){
        if(!Ss4ArtStart(0,index)){puts("null");return 0;}
        row=ss4_art_sound[index];
    }else if(!strcmp(mode,"direct")){
        /* The command that starts this direct special. */
        int found=-1;
        for(uint8_t m=0;m<4&&found<0;m++)for(uint8_t b=0;b<4;b++)
            if(BYTE(ss4_special_lookup[id][m][b])==index&&(id||m||b)){found=m*4+b;break;}
        if(found<0){puts("null");return 0;}
        uint8_t m=found>>2,b=found&3;
        if(!(m<2?Ss4SpecialInput(0,m,255,b):Ss4SpecialInput(0,255,m,b))){puts("null");return 0;}
        row=ss4_direct_cue[index];
#endif
    }else if(!strcmp(mode,"victory")){
        game.dizzy_threshold[0]|=SS4_UNARMED;
        Ss4State(0,SS4_G_VICTORY,index?BYTE(ss4_final_victories[id]):SS4_VICTORY);
        Ss4CueLater(0,ss4_bare_victory_sound[id][index]);row=ss4_bare_victory_sound[id][index];
    }else{
        game.dizzy_threshold[0]|=SS4_UNARMED;
        if(!strcmp(mode,"system")){
            if(BYTE(ss4_system_lookup[id][index])==255){puts("null");return 0;}
            Ss4SystemAttack(0,index);row=ss4_bare_sound[id][16+index];
        }else if(!strcmp(mode,"dash")){
            Ss4StartAttack(0,4+index,SS4_G_DASH_ATTACK,BYTE(ss4_dash_attacks[id][index]));row=ss4_bare_sound[id][20+index];
        }else{
            uint8_t crouch=index>=8,move=index&3;
            uint8_t state=move==3?(crouch?G_CROUCH_KICK:G_KICK):(crouch?G_CROUCH_PUNCH:G_PUNCH);
            Ss4StartAttack(0,index,state,SS4_ATTACK+index);row=ss4_bare_sound[id][index];
        }
    }
    printf("{\"request\":%u,\"delay\":%u,\"state\":%u,\"cues\":[",BYTE(row[0]),BYTE(row[1]),game.fighter[0].state);
    watch(-1);
    for(int t=0;t<300;t++){GameStep(0,0);watch(t);}
    puts("]}");
    return 0;
}
