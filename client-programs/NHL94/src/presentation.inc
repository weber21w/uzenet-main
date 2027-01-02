/* Native-pixel presentation. None of these helpers mutate simulation state. */
static volatile uint8_t old_flash[2];
static uint8_t flash_phase,old_icon_x[2][4],old_icon_y[2][4];
static uint8_t ui_active,ui_shadow_on,ui_face_now,ui_icons,ui_icon_x[4],ui_icon_y[4];
static const char *ui_banner;
static uint8_t ui_pen_count,ui_lc;
/* Penalty, goal, injury and line-change text reuse lines[] while live. */
static uint8_t old_shadow_x[2],old_shadow_y[2],old_face_x[2],old_call[2];
static uint8_t ui_live(void){return nhl_scene==1&&!(copy[2]&69);}
static uint8_t ui_color(uint8_t seat){return flash_phase?2:(seat==0?4:seat==1?9:seat==2?15:3);}
static void ui_glyph(char c,int x,int y,int top,uint8_t color){
    if(y<top||y>=top+5)return;
    uint8_t i=c>='A'&&c<='Z'?c-'A'+11:c>='0'&&c<='9'?c-'0'+1:0;
    uint8_t row=pgm_read_byte(nhl_font+i*5+y-top);
    for(uint8_t b=0;b<3;b++)if(row&(4>>b))pixel(x+b,color);
}
static int ui_target(uint8_t slot){
    if(!ui_live()||!(copy[VIEW_FLAGS]&VIEW_ICON_PASS)||copy[VIEW_ICON_SEAT]>=4)return -1;
    uint8_t o=(copy[slot<2?VIEW_ICON_BA:VIEW_ICON_YX]>>((slot&1)*4))&15;
    return o<12&&copy[13+o*4]!=255?o:-1;
}
static uint8_t ui_face(void){return ui_live()&&(copy[VIEW_FLAGS]&VIEW_FACEOFF)?(copy[60]<64?72:4):255;}
/* Keep flash-string selections out of AVR SRAM lookup tables. */
__attribute__((optimize("no-tree-switch-conversion")))
static const char *ui_call(void){
    if(!ui_live()||!(copy[VIEW_FLAGS]&VIEW_STOPPED))return 0;
    switch(copy[VIEW_WHISTLE]){
        case 12:return PSTR("ICING");case 18:case 6:return PSTR("OFF SIDES");
        case 14:return PSTR("GOAL");case 2:return 0;
        case 8:return PSTR("GOALIE HOLD");case 36:return PSTR("PENALTY SHOT");case 0:case 10:return 0;
        default:return PSTR("PENALTY");
    }
}
static uint8_t ui_shadow(void){return ui_live()&&(copy[VIEW_FLAGS]&VIEW_AIRBORNE)&&copy[VIEW_GROUND_Y]!=255;}
__attribute__((optimize("no-tree-switch-conversion")))
static const char *ui_pen_name(uint8_t code){
    switch(code){
        case 20:case 28:return PSTR("ROUGHING");case 24:return PSTR("CHARGING");
        case 26:return PSTR("SLASHING");case 30:return PSTR("CROSS CHECK");
        case 32:return PSTR("HOOKING");case 34:return PSTR("TRIPPING");
        case 38:return PSTR("INTERFERENCE");case 40:return PSTR("HOLDING");
        case 42:case 44:return PSTR("FIGHTING");case 46:return PSTR("INSTIGATOR");
        default:return PSTR("PENALTY");
    }
}
static const char lc_names[7][4] PROGMEM={"SC1","SC2","CHK","PP1","PP2","PK1","PK2"};
static __attribute__((noinline)) void ui_prepare(void){
    ui_active=ui_live();ui_shadow_on=ui_shadow();ui_face_now=ui_face();ui_banner=ui_call();ui_icons=0;
    ui_pen_count=0;ui_lc=0;
    if(ui_active&&(copy[VIEW_FLAGS]&VIEW_PENALTIES)){
        ui_pen_count=(copy[VIEW_FLAGS]>>VIEW_PENALTY_COUNT_SHIFT)&3;
        ui_banner=(copy[VIEW_FLAGS]&VIEW_PENALTY_MORE)?PSTR("PENALTIES MORE"):PSTR("PENALTIES");
        for(uint8_t n=0;n<ui_pen_count;n++){
            uint8_t at=VIEW_PENALTY_BASE+n*12,term=copy[at+8];
            snprintf_P(lines[n],28,PSTR("%S %u %S %u:00"),term&128?PSTR("AWAY"):PSTR("HOME"),copy[at+4],ui_pen_name(copy[at]),term&127);
        }
    }else if(ui_active&&(copy[VIEW_FLAGS]&VIEW_STOP_DETAIL)){
        char tag[4];
        if(copy[VIEW_WHISTLE]==14){
            uint8_t gf=copy[26],sc=copy[30],a1=copy[34],a2=copy[38];
            team_tag(copy[(gf&1)?271:270],tag);
            ui_banner=(gf&2)?PSTR("HAT TRICK"):((gf>>2)==1?PSTR("GOAL PPG"):((gf>>2)==2?PSTR("GOAL SHG"):PSTR("GOAL")));
            ui_pen_count=1;
            if(a1!=255&&a2!=255)snprintf_P(lines[0],28,PSTR("%s N%u A %u %u"),tag,sc,a1,a2);
            else if(a1!=255)snprintf_P(lines[0],28,PSTR("%s N%u A %u"),tag,sc,a1);
            else snprintf_P(lines[0],28,PSTR("%s N%u UNASSISTED"),tag,sc);
        }else if(copy[26]&128){
            team_tag(copy[(copy[26]&1)?271:270],tag);
            ui_banner=PSTR("INJURY");ui_pen_count=1;
            snprintf_P(lines[0],28,PSTR("%s N%u OUT %S"),tag,copy[30],(copy[26]&2)?PSTR("GAME"):PSTR("PERIOD"));
        }
    }else if(ui_active&&(copy[VIEW_FLAGS]&VIEW_LINE_CHANGE)&&!ui_banner){
        char tag[4];team_tag(copy[(copy[30]&128)?271:270],tag);
        uint8_t pos=(uint8_t)snprintf_P(lines[0],28,PSTR("%s"),tag);
        static const char btn_c[3] PROGMEM={'Y','B','A'};
        for(uint8_t k=0;k<3;k++){
            uint8_t ch=copy[34+k*4];
            if(ch<7&&pos<21)pos+=(uint8_t)snprintf_P(lines[0]+pos,28-pos,PSTR(" %c:%S"),pgm_read_byte(btn_c+k),lc_names[ch]);
        }
        ui_lc=1;
    }
    for(uint8_t slot=0;slot<4;slot++){
        int o=ui_target(slot);ui_icon_x[slot]=255;if(o<0)continue;
        int x=copy[12+o*4];if(x>191)x-=256;if(x<3)x=3;if(x>124)x=124;
        int y=(int)copy[13+o*4]-64;if(y<9)y=9;if(y>86)y=86;
        ui_icon_x[slot]=x;ui_icon_y[slot]=y;ui_icons=1;
    }
}
static void ui_mark(void){
    for(uint8_t s=0;s<4;s++){
        if(old_icon_x[back][s]!=255)mark((int)old_icon_x[back][s]-3,(int8_t)old_icon_y[back][s],7,9);
        if(ui_icon_x[s]!=255)mark((int)ui_icon_x[s]-3,ui_icon_y[s],7,9);
    }
    if(old_shadow_x[back]!=255)mark((int)old_shadow_x[back]-2,(int8_t)old_shadow_y[back]-1,5,3);
    if(ui_shadow_on)mark((int)copy[60]-2,(int)copy[VIEW_GROUND_Y]-9,5,3);
    if(old_face_x[back]!=255)mark(old_face_x[back],19,52,52);
    uint8_t face=ui_face_now;if(face!=255)mark(face,19,52,52);
    if(old_call[back]||ui_banner||ui_lc)mark(4,9,120,old_call[back]==2||ui_pen_count?31:9);
    for(uint8_t i=0;i<count;i++)if(objects[i].key==0xffff)mark(objects[i].x,objects[i].y,5,3);
}
static void ui_under(uint8_t y){
    if(!ui_shadow_on)return;
    int dy=(int)y-((int)copy[VIEW_GROUND_Y]-8),x=copy[60];
    if(dy<-1||dy>1)return;
    int width=dy?1:2;
    for(int dx=-width;dx<=width;dx++)pixel(x+dx,flash_phase?5:1);
}
/* Faceoff runs are bounded inside the 52-pixel panel. Paint whole packed
 * bytes where possible instead of touching both nibbles separately. */
static void ui_span(uint8_t x,uint8_t n,uint8_t color){
    if(x&1){pixel(x++,color);n--;}
    uint8_t pairs=n>>1;memset(work+(x>>1),color*17,pairs);
    if(n&1)pixel(x+pairs*2,color);
}
static void ui_face_row(uint8_t frame,uint8_t palette,uint8_t flip,int x,uint8_t y){
    uint16_t row;
    if(!frame){if(y<30||y>=70)return;row=400+y-30;}
    else{if(frame>10||y<28||y>=68)return;row=(uint16_t)(frame-1)*40+y-28;}
    uint16_t at=pgm_read_word(faceoff_rows+row);uint8_t px=0;
    while(px<48){
        uint8_t b=pgm_read_byte(faceoff_data+at++),n=(b&15)+1,c=b>>4;
        if(n>48-px)n=48-px;
        if(c){
            if(frame&&frame<7)c=pose_lut[palette*16+c];
            else if(custom_pal){if(c==10)c=1;else if(c==12)c=8;}
            ui_span(x+(flip?48-px-n:px),n,c);
        }
        px+=n;
    }
}
static void ui_over(uint8_t y){
    if(!ui_active)return;
    if(ui_icons)for(uint8_t s=0;s<4;s++){
        if(ui_icon_x[s]==255)continue;
        int top=ui_icon_y[s],dy=(int)y-top,x=ui_icon_x[s];
        if(dy<0||dy>=9)continue;
        uint8_t color=ui_color(copy[VIEW_ICON_SEAT]);
        for(int dx=-3;dx<=3;dx++)pixel(x+dx,dy==0||dy==8||dx==-3||dx==3?color:1);
        ui_glyph(s==0?'B':s==1?'A':s==2?'Y':'X',x-1,y,top+2,2);
    }
    const char *call=ui_banner;
    if(call&&y>=9&&y<(ui_pen_count?19+ui_pen_count*7:18)){
        if(ui_pen_count)memset(work+2,0x11,60);else memset(work+16,0x11,32);
        int x=(128-(int)strlen_P(call)*4)/2;char c;for(; (c=pgm_read_byte(call));call++,x+=4)ui_glyph(c,x,y,11,2);
        for(uint8_t n=0;n<ui_pen_count;n++)text(lines[n],y,19+n*7,2);
    }else if(ui_lc&&y>=9&&y<18){
        memset(work+2,0x11,60);text(lines[0],y,11,2);
    }
    uint8_t face=ui_face_now;
    if(face!=255&&y>=19&&y<71){
        uint8_t dy=y-19;
        for(uint8_t x=0;x<52;x++){if(y>=30&&y<70&&x>=2&&x<50)continue;pixel(face+x,!x||x==51||!dy||dy==51?2:dy<8?1:6);}
        const char *title=PSTR("FACE OFF");int x=face+10;char c;
        for(;(c=pgm_read_byte(title));title++,x+=4)ui_glyph(c,x,y,21,2);
        ui_face_row(0,0,0,face+2,y);
        uint8_t flip=copy[VIEW_FACE_FLIPS];
        ui_face_row(copy[VIEW_FACE_HOME],0,flip&1,face+2,y);
        ui_face_row(copy[VIEW_FACE_AWAY],1,flip&2,face+2,y);
        ui_face_row(copy[VIEW_FACE_REF],0,flip&4,face+2,y);
    }
}
static void ui_remember(void){
    old_flash[back]=flash_phase;
    for(uint8_t s=0;s<4;s++){
        old_icon_x[back][s]=ui_icon_x[s];old_icon_y[back][s]=ui_icon_y[s];
    }
    old_shadow_x[back]=ui_shadow_on?copy[60]:255;old_shadow_y[back]=copy[VIEW_GROUND_Y]-8;
    old_face_x[back]=ui_face_now;old_call[back]=ui_pen_count?2:(ui_banner||ui_lc?1:0);
}
