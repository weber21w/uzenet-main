#include <cstdio>
#include <vector>
#include "snes9x.h"
#include "sdd1emu.h"
int main(int argc,char**argv){
    if(argc!=4)return 2;
    FILE*f=fopen(argv[1],"rb");if(!f)return 3;std::vector<uint8>rom(4194304);if(fread(rom.data(),1,rom.size(),f)!=rom.size())return 4;fclose(f);
    FILE*in=fopen(argv[2],"rb"),*out=fopen(argv[3],"wb");if(!in||!out)return 5;
    uint32 pair[2];uint8 decoded[65536];
    while(fread(pair,sizeof(pair),1,in)==1){if(pair[0]>=rom.size()||pair[1]>65536)return 6;SDD1_decompress(decoded,rom.data()+pair[0],pair[1]);fwrite(decoded,1,pair[1],out);}
    fclose(in);fclose(out);return 0;
}
