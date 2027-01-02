/* MKFX freeze_blast: an independent, fixed-center foreground effect.
 * Each clone can produce creation, death and victim blasts within36 fields.
 * Two clones therefore need six objects; the256-tick cooldown prevents reuse. */
#include "psx_freeze_assets.h"
typedef struct __attribute__((packed)){s16 x,y;u8 age;} MkFreezeBlast;
MkFreezeBlast mk_freeze_blast[6];
u8 mk_freeze_count;
/* Consumed after this fighter yields, before the next fighter is visited.
 * Interrupts never access this foreground-only child request. */
static u8 freeze_pending;
_Static_assert(sizeof(MkFreezeBlast)==5,"Freeze effect state ABI");
static __attribute__((noinline)) void FreezeStep(void){
    MkFreezeBlast *read=mk_freeze_blast,*write=mk_freeze_blast;
    u8 remaining=mk_freeze_count,count=0;
    while(remaining--){
        if(++read->age<=PSX_FREEZE_BLAST_FIELDS){*write++=*read;count++;}
        read++;
    }
    mk_freeze_count=count;
}
static void FreezeReset(void){
    mk_freeze_count=0;freeze_pending=0;
}
static void FreezeStart(PsxBox b){
    if(mk_freeze_count>=6)return;
    s16 freshX=b.left+((b.right-b.left)>>1),freshY=b.top+((b.bottom-b.top)>>1);
    /* MKOBJ insert_object/sort_list: ascending Y in painter order, with
       a new equal-Y object behind the older one. Fixed roots never reorder. */
    MkFreezeBlast *p=mk_freeze_blast+mk_freeze_count++;
    while(p!=mk_freeze_blast&&(p-1)->y>=freshY){*p=*(p-1);p--;}
    p->x=freshX;p->y=freshY;p->age=1;
}
static void FreezePlayer(u8 i){
    FreezeStart(PsxHurt(i,128));
}
