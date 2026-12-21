#include <assert.h>
#include <stdio.h>
#include "game/core.h"
#include "storage/assets.h"
int main(int argc,char **argv){
    assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);assert(game_asset_room(14));
    for(unsigned i=0;i<3;i++){
        int kind=fgetc(f);assert(kind==67||kind==71||kind==95);
        for(unsigned random=0;random<256;random++){int expected=fgetc(f);assert(expected>=0);assert(game_loot(kind,random)==expected);}
    }
    assert(fgetc(f)==EOF);fclose(f);puts("PASS all 768 native dungeon loot outcomes vs original death routine");return 0;
}
