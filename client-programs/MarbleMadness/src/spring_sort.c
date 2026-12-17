#include <stdint.h>
extern uint8_t vram[];
typedef struct __attribute__((packed)){uint8_t x,y,pose,owner;} Pose;
typedef struct __attribute__((packed)){uint16_t ground;uint8_t index;} Key;
typedef struct __attribute__((packed)){uint16_t u,v;} Point;
/* Exact F04B/FEFB/FF2D adjacent exchanges. A spring uses the setup command's
   U/V thresholds for overlap priority; two springs retain ground sorting. */
__attribute__((noinline,used,externally_visible)) void MmDirectSortSpringPoses(uint8_t count){
    Pose *poses=(Pose *)(void *)vram;Key *keys=(Key *)(void *)(vram+80);
    Point *points=(Point *)(void *)(vram+104),*cuts=(Point *)(void *)(vram+172);
    for(uint8_t n=count;n>=2;--n){
        for(uint8_t i=0;i<n-1;++i){
            uint8_t a=keys[i].index,b=keys[i+1].index;
            uint8_t left=poses[a].pose>=253,right=poses[b].pose>=253,swap;
            if(left!=right){
                Point *p=points+(left?b:a),*c=cuts+poses[left?a:b].owner;
                uint8_t behind=p->u<c->u && p->v<c->v;
                swap=left?behind:!behind;
            }else swap=keys[i].ground>=keys[i+1].ground;
            if(swap){Key k=keys[i];keys[i]=keys[i+1];keys[i+1]=k;}
        }
    }
}
