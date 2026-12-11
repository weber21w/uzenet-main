/* Persistent native oracle for comparing the server with the shipping C rules. */
#include "../Backgammon.h"
#include <stdio.h>
#include <string.h>
int main(void) {
    char line[256],hex[115];
    while(fgets(line,sizeof(line),stdin)) {
        if(sscanf(line,"%114s",hex)!=1 || strlen(hex)!=114) return 1;
        BGState s; unsigned value;
        for(unsigned i=0;i<57;i++) { if(sscanf(hex+i*2,"%2x",&value)!=1) return 1; ((unsigned char *)&s)[i]=value; }
        BGMove m[BG_MAX_MOVES]; unsigned n=BG_LegalMoves(&s,m);
        printf("%u",n);
        for(unsigned i=0;i<n;i++) printf(" %u,%u,%u,%u",m[i].src,m[i].dest,m[i].die,m[i].hit);
        putchar('\n'); fflush(stdout);
    }
    return 0;
}
