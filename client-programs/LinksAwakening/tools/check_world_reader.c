#include <stdio.h>
#include <stdint.h>
#include <assert.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "../world.h"
static FILE *file;
static uint8_t readfile(uint32_t at,void *dst,uint16_t n){return !fseek(file,at,SEEK_SET)&&fread(dst,1,n,file)==n;}
int main(int argc,char **argv){
    if(argc!=2 || !(file=fopen(argv[1],"rb")))return 1;
#ifdef _WIN32
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    uint8_t data[400];
    assert(!WorldRoom(readfile,4,0,0,data,data+80));
    assert(!WorldRoom(readfile,3,32,0,data,data+80));
    assert(!WorldRoom(readfile,0,0,2,data,data+80));
    for(int group=0;group<4;group++)for(int index=0;index<(group==3?32:256);index++)for(int state=0;state<2;state++){
        int valid=WorldRoom(readfile,group,index,state,data,data+80);
        putchar(valid);if(valid)fwrite(data,1,400,stdout);
    }
    fclose(file);return 0;
}
