#include <assert.h>
#include <stdio.h>
#include "game/core.c"
int main(int argc,char **argv){
    assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);
    for(unsigned mode=0;mode<5;mode++)for(int y=-40;y<=40;y++)for(int x=-40;x<=40;x++){
        int expected=fgetc(f);assert(expected!=EOF);
        int actual=mode?axe_contact(71,mode-1,21,x,y):body_contact(71,x,y);
        if(actual!=expected){fprintf(stderr,"Bat collision mode %u at %d,%d: %d != %d\n",mode,x,y,actual,expected);return 1;}
    }
    assert(fgetc(f)==EOF);fclose(f);puts("PASS 32805 native bat body/axe collision boundaries vs original box 46");return 0;
}
