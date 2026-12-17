/* Defeat body CHR stages plus native FCB9's independent 28-step face. */
#include <stdint.h>
#include <avr/pgmspace.h>
typedef struct __attribute__((packed)){uint8_t x,y,pose,owner;} ScenePose;
extern const uint8_t direct_black_poses[],direct_black_face_poses[],direct_black_offsets[],direct_pose_cells[] PROGMEM;
extern const uint16_t direct_pose_offsets[] PROGMEM;
extern void MmDirectEmitPose(const uint8_t *,uint8_t *,const ScenePose *,uint8_t);
uint8_t MmDirectBlackCells(uint8_t *out,const ScenePose *p){
    uint8_t body=0,face=p->owner,n=0;
    if(face>=168){body=face-168;face=255;}
    else{while(face>=28){face-=28;++body;}body+=5;}
    uint8_t pose=pgm_read_byte(direct_black_poses+body);
    const uint8_t *data=direct_pose_cells+pgm_read_word(direct_pose_offsets+pose);
    uint8_t limit=pgm_read_byte(data+1);
    if(limit && p->y>=limit)return 0;
    n=pgm_read_byte(data);MmDirectEmitPose(data+2,out,p,n);
    if(face<28){
        ScenePose anchor=*p;
        anchor.x+=pgm_read_byte(direct_black_offsets+body*2);
        anchor.y+=pgm_read_byte(direct_black_offsets+body*2+1);
        pose=pgm_read_byte(direct_black_face_poses+face);
        data=direct_pose_cells+pgm_read_word(direct_pose_offsets+pose);
        uint8_t more=pgm_read_byte(data);
        MmDirectEmitPose(data+2,out+n*3,&anchor,more);n+=more;
    }
    return n;
}
