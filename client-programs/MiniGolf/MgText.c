#include "MgText.h"
#include <avr/pgmspace.h>
#include <string.h>
extern volatile u8 render_lines_count;
void MgTextClear(u8 first,u8 count){
    if(first>=MG_TEXT_ROWS)return;
    if(count>MG_TEXT_ROWS-first)count=MG_TEXT_ROWS-first;
    memset(vm22_text+(u16)first*MG_TEXT_COLS,' ',(u16)count*MG_TEXT_COLS);
}
u8 MgTextPut(u8 row,u8 col,const char *text){
    if(row>=MG_TEXT_ROWS)return col;
    while(col<MG_TEXT_COLS && *text){u8 c=*text++;vm22_text[(u16)row*MG_TEXT_COLS+col++]=(c>=32 && c<=126)?c:'?';}
    return col;
}
u8 MgTextPutP(u8 row,u8 col,const char *text){
    if(row>=MG_TEXT_ROWS)return col;
    u8 c;while(col<MG_TEXT_COLS && (c=pgm_read_byte(text++)))vm22_text[(u16)row*MG_TEXT_COLS+col++]=(c>=32 && c<=126)?c:'?';
    return col;
}
u8 MgTextNumber(u8 row,u8 col,u16 v){
    char buf[6];u8 n=5;buf[n]=0;do{buf[--n]='0'+v%10;v/=10;}while(v);return MgTextPut(row,col,buf+n);
}
void MgTextCommit(void){
    u8 rows=MG_TEXT_ROWS;
    while(rows){u8 used=0;for(u8 col=0;col<MG_TEXT_COLS;col++)if(vm22_text[(u16)(rows-1)*MG_TEXT_COLS+col]>' ')used=1;
        if(used)break;rows--;}
    vm22_text[MG_TEXT_COLS*MG_TEXT_ROWS]=' ';
    render_lines_count=128+rows*8;
}
