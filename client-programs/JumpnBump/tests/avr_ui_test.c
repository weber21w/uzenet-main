/* Native assembly UI/ABI against independent state and protocol models. */
#include <stdint.h>
#include <string.h>
volatile uint8_t core_result,ui_result;
volatile uint32_t core_cases,core_clocks[54];
uint8_t rcproam_vm_ram_tiles[135],hud_score_cache[4],jnb_un_stage,jnb_un_active;
uint8_t vsync_counter;
extern uint8_t jnb_ui_menu,jnb_ui_row,jnb_ui_owner,jnb_chat_flags,jnb_chat_stamp;
extern uint8_t JnbCheckCoreAbi(void (*)(void),uint16_t,uint16_t);
extern void JnbUiControl(void),JnbChatReceive(void),UiOpCall(void),UiGlyphCall(void),UiFooterCall(void);
static uint8_t buf[30],before[30],leave_calls,title_calls,line_calls,line_kind,line_row;
static uint16_t spi_at;
static void fail(uint8_t n){core_result=n;for(;;);}
void JnbUzeNet_Quit(void){if(jnb_un_active)leave_calls++;}
void JnbUzeNet_Title(void){
    title_calls++;jnb_un_stage=5;jnb_ui_menu=jnb_ui_row=jnb_ui_owner=jnb_chat_flags=jnb_chat_stamp=0;
}
void SpiRamSeqWriteStart(uint8_t bank,uint16_t address){if(bank || address<0xd090 || address>0xd0ab)fail(20);spi_at=address-0xd090;}
void SpiRamSeqWriteU8(uint8_t v){if(spi_at>=28)fail(21);buf[1+spi_at++]=v;}
void SpiRamSeqWriteEnd(void){}
void SpiRamReadInto(uint8_t bank,uint16_t address,void *p,uint16_t n){
    if(bank || address!=0xd090 || n!=28)fail(22);memcpy(p,buf+1,28);
}
void JnbTextLine(uint16_t sy,const uint8_t *text,uint8_t mode){
    if(sy<256 || sy>263)fail(23);line_calls++;line_row=sy-256;
    line_kind=!text?0:(mode&128)?3:jnb_ui_menu;
    if(line_kind==3 && memcmp(text,buf+1,mode&127))fail(24);
}
static uint8_t glyph(uint8_t c){
    if(c>='A' && c<='Z')return c-'A';
    if(c>='1' && c<='9')return c-'1'+26;
    if(c=='0')return 35;
    return c==' '?255:c=='.'?37:c==','?38:c=='-'?39:c=='<'?40:c=='>'?41:36;
}
int main(void){
    for(uint8_t stage=0;stage<7;stage++)for(uint8_t active=0;active<2;active++)for(uint8_t choice=0;choice<4;choice++)for(uint16_t p=0;p<256;p++){
        uint8_t menu=choice==3?128:choice;
        uint8_t expected=menu,end=stage,quit=0;
        if(stage==3){
            if(!menu){if(p&8)expected=1;}
            else if(menu==128){expected=p?128:0;}
            else{
                if(p&80)expected=1;if(p&160)expected=2;
                if(p&8)expected=128;
                else if(p&1){if(expected==2){quit=1;end=5;expected=0;}else expected=128;}
            }
        }
        jnb_un_stage=stage;jnb_un_active=active;jnb_ui_menu=menu;leave_calls=title_calls=0;
        if(!JnbCheckCoreAbi(JnbUiControl,p,p))fail(1);
        if(jnb_ui_menu!=expected || jnb_un_stage!=end || title_calls!=quit || leave_calls!=(quit&&active))fail(2);
        core_cases++;
    }
    for(uint16_t c=0;c<256;c++){
        if(!JnbCheckCoreAbi(UiGlyphCall,c,0) || ui_result!=glyph(c))fail(3);core_cases++;
    }
    for(uint16_t f=0;f<256;f++)for(uint16_t delta=0;delta<256;delta++){
        jnb_chat_flags=f;jnb_chat_stamp=91;vsync_counter=91+delta;
        uint8_t op=f&128?0:f&64?7:delta>=30?6:0;
        if(!JnbCheckCoreAbi(UiOpCall,0,0))fail(4);
        if(ui_result!=op || jnb_chat_flags!=(op==7?(f&191):f) || jnb_chat_stamp!=(op==6?vsync_counter:91))fail(5);
        core_cases++;
    }
    for(uint8_t total=0;total<130;total++)for(uint8_t offset=0;offset<130;offset+=7)for(uint8_t n=0;n<=26;n++)for(uint8_t count=0;count<=28;count+=14){
        uint8_t size=n-8,remaining=total-offset;
        uint8_t valid=n>=9 && n<=22 && total && total<=128 && offset<total && size<=remaining &&
            (size==14 || size==remaining) && offset%28==count && count<15;
        memset(buf,0xa5,30);memcpy(before,buf,30);rcproam_vm_ram_tiles[6]=total;rcproam_vm_ram_tiles[7]=offset;
        for(uint8_t i=0;i<18;i++)rcproam_vm_ram_tiles[8+i]=(uint8_t)(total*17+offset*3+i);
        jnb_chat_flags=count;jnb_chat_stamp=91;vsync_counter=37;
        uint8_t flags=64,stamp=91;
        if(valid){
            for(uint8_t i=0;i<size;i++){uint8_t c=rcproam_vm_ram_tiles[8+i];before[1+count+i]=(c>='a' && c<='z')?c-32:c;}
            flags=64+count+size;
            if(count+size==28 || size==remaining){flags|=128;stamp=37;}
        }
        if(!JnbCheckCoreAbi(JnbChatReceive,n,0))fail(6);
        if(jnb_chat_flags!=flags || jnb_chat_stamp!=stamp || memcmp(buf,before,30))fail(7);
        core_cases++;
    }
    jnb_ui_menu=jnb_ui_owner=jnb_ui_row=0;jnb_chat_flags=128+64+28;jnb_chat_stamp=0;
    uint8_t owner=0,row=0,flags=jnb_chat_flags,stamp=0;
    for(uint16_t t=0;t<700;t++){
        jnb_ui_menu=t>=20 && t<240?1:t>=300 && t<340?2:0;vsync_counter=t;
        uint8_t selected=jnb_ui_menu;
        if(selected)stamp=vsync_counter;
        if(!selected && (flags&128)){
            if((uint8_t)(vsync_counter-stamp)>=180 && !row)flags=64;
            else selected=3;
        }
        if(owner!=selected){owner=selected;row=1;if(owner==3)stamp=vsync_counter;}
        uint8_t expected_calls=!!row,expected_row=row-1,result=row?1:owner;
        if(row){if(++row==9)row=0;}
        line_calls=0;
        if(!JnbCheckCoreAbi(UiFooterCall,0,0))fail(8);
        if(jnb_ui_owner!=owner || jnb_ui_row!=row || jnb_chat_flags!=flags || jnb_chat_stamp!=stamp || ui_result!=result ||
           line_calls!=expected_calls || (line_calls && (line_row!=expected_row || line_kind!=owner)))fail(9);
        core_cases++;
    }
    core_result=165;for(;;);
}
