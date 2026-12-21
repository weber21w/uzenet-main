/* Original CD graph (40410), tokens (40650), cancel lock and hit confirmation.
 * Every fighter shares the tokens; nodes live beside the combat bank as a
 * clip, fall and scale masks, then raw, earliest age and reaction per hit.
 * Nodes 25 and 26 are the second and third versions of the standing B. */
static __attribute__((noinline)) uint8_t Ss4ComboFlags(uint8_t i){return game.fighter[i].state==SS4_G_COMBO?64:0;}
SS4_SHARED void Ss4ComboRead(uint8_t i,uint16_t offset,uint8_t *out,uint8_t bytes){
    uint32_t address=Ss4Bank(ss4+i)+SS4_DWORD(ss4_combo_paths[FighterIdentity(i)])+offset;
#ifdef __AVR__
    AudioRead(address,out,bytes);
#else
    memcpy(out,ss4_frame_data+address,bytes);
#endif
}
static __attribute__((noinline)) void Ss4ComboBegin(uint8_t i,uint8_t node){
    if(node==5&&(game.combo_hits[i]&15)>1)
        node=game.special_strength[i]==5||game.special_strength[i]>24?26:25;
    uint8_t clip;Ss4ComboRead(i,node*SS4_COMBO_NODE_BYTES,&clip,1);
    Ss4State(i,SS4_G_COMBO,clip);
    game.special_strength[i]=node;
#ifdef SS4_COMBO_CUES
    Ss4CueLater(i,ss4_combo_sound[FighterIdentity(i)][node]);
#endif
    if(node==1)game.fighter[i].hit_done=1;
    else{
        game.juggle_hits[i]=0;
#ifndef SS4_COMBO_CUES
        game_sfx[i]=BYTE(ss4_swing_sfx[FighterIdentity(i)][0]);
#endif
    }
    Ss4ApplyFrame(i);
}
static void Ss4ComboInput(uint8_t i,uint16_t input,uint16_t edge){
    if(game.special_strength[i]==20||!(edge&(G_B|G_Y|G_X|G_A))||game.pending_normal[i])return;
    uint8_t position=game.combo_hits[i];
    uint8_t column=position&15;
    if(column>=15)return;
    uint16_t forward=game.fighter[i].face?G_LEFT:G_RIGHT;
    uint8_t neo=((input&G_UP)?1:0)|((input&G_DOWN)?2:0)|
        ((input&forward)?8:0)|((input&(forward^G_LEFT^G_RIGHT))?4:0)|
        ((edge&G_B)?16:0)|((edge&G_Y)?32:0)|((edge&G_X)?64:0)|((edge&G_A)?128:0);
    const uint8_t (*graph)[16]=ss4_combo_graphs[BYTE(ss4_combo_graph[FighterIdentity(i)])];
    for(uint8_t row=position>>4;row<12;row++){
        uint8_t token=BYTE(graph[row][column]);
        if(token==255)break;
        if(!token)continue;
        if((neo&BYTE(ss4_combo_tokens[token][0]))!=BYTE(ss4_combo_tokens[token][1]))continue;
        uint8_t node=BYTE(ss4_combo_tokens[token][2]),clip;
        if(node==255)break;
        Ss4ComboRead(i,node*SS4_COMBO_NODE_BYTES,&clip,1);
        if(clip==255)break;
        game.combo_hits[i]=(row<<4)|(column+1);
        game.pending_normal[i]=node+1;
        return;
    }
}
static void Ss4ComboTick(uint8_t i,uint16_t input,uint16_t edge){
    Fighter *f=game.fighter+i;Ss4Playback *p=ss4+i;
    Ss4ComboInput(i,input,edge);
    if(p->freeze){p->freeze--;return;}
    if(f->age<255)f->age++;
    uint8_t node=game.special_strength[i];
    if((game.juggle_hits[i]&128)&&(p->frame.count&128)){
        uint8_t next=game.pending_normal[i];
        if(next){game.pending_normal[i]=0;Ss4ComboBegin(i,next-1);return;}
        if(!node){Ss4ComboBegin(i,1);return;}
    }
    if(!Ss4Advance(p)){
        if(node==20){
            uint8_t identity=FighterIdentity(i);
            ss4_rage[i]=SS4_RAGE_CAP;ss4_rage_left[i]=WORD(ss4_profiles[identity].rage_duration);
            game.super[i]=G_MAX_SUPER;
        }
        game.pending_normal[i]=game.combo_hits[i]=game.juggle_hits[i]=0;
        Ss4State(i,G_IDLE,SS4_IDLE);
    }
    Ss4ApplyFrame(i);
}
