#include "motion.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif

uint8_t MmMotionAxes(uint8_t raw,uint8_t control90){
    uint8_t axes=0;
    if(raw&4)axes|=control90?1:3;
    if(raw&8)axes|=control90?4:12;
    if(raw&2)axes|=control90?8:9;
    if(raw&1)axes|=control90?2:6;
    return axes;
}

void MmMotionForce(MmMotion *m,uint8_t axis,uint8_t negative,uint8_t amount,
                   uint8_t actor,uint8_t grip,uint8_t impulse){
    uint8_t mask=1u<<axis;
    if(!!(m->negative&mask)!=!!negative){
        if(m->speed[axis]<amount){m->speed[axis]=0;m->negative^=mask;}
        else m->speed[axis]-=amount;
    }else{
        uint16_t value=m->speed[axis]+amount;
        if(value&0xff00){
            if(actor>=2 || (grip && !impulse))value&=0xff00;
            else if(value&128)value=(value&0xff00)|127;
        }
        m->speed[axis]=value;
    }
}

void MmMotionControl(MmMotion *m,uint8_t axes,uint8_t amount,uint8_t actor,
                     uint8_t grip,uint8_t impulse){
    /* V+,U+,V-,U- in exactly the native order, including opposites. */
    for(uint8_t order=0;order<4;++order,axes>>=1)
        if(axes&1)MmMotionForce(m,(order+1)&1,order>>1,amount,actor,grip,impulse);
}

void MmMotionDrag(MmMotion *m,uint8_t axis,uint8_t amount){
    uint16_t value=m->speed[axis]-amount;
    m->speed[axis]=value&0x8000?0:value;
}

void MmMotionIntegrate(const MmMotion *m,MmCoordinate position[2]){
    for(uint8_t axis=0;axis<2;++axis){
        if(m->negative&(1u<<axis)){
            MmCoordinate value=(position[axis]-m->speed[axis])&0xffffffUL;
            position[axis]=value&0x800000UL?0:value;
        }else position[axis]=(position[axis]+m->speed[axis])&0xffffffUL;
    }
}

void MmMotionReflect(MmMotion *m){
    uint16_t u=m->speed[0],v=m->speed[1],difference=u-v;
    m->speed[0]=v>>1;m->speed[1]=u>>1;
    m->negative^=difference&0x8000?2:1;
}

void MmMotionWall(MmMotion *m,MmCoordinate position[2],const MmCoordinate previous[2]){
    uint8_t side[2];
    for(uint8_t axis=0;axis<2;++axis){
        uint16_t base=(previous[axis]>>8)&0xfff8;
        uint16_t delta=(uint16_t)((position[axis]-(uint32_t)base*256)>>8);
        side[axis]=delta&0x8000?0:((uint8_t)delta<8?1:2);
    }
    /* Table 8AC7: reflect the crossed axis, or both in the center. A corner
       compares unsigned speed magnitudes to choose its response. */
    uint8_t flip=side[1]==1?(side[0]==1?3:1):
                 (side[0]==1?2:(m->speed[0]>=m->speed[1]?2:1));
    m->negative^=flip;position[0]=previous[0];position[1]=previous[1];
}

uint8_t MmMotionRamp(MmMotion *m,uint8_t course,uint16_t u,uint16_t v,uint16_t depth){
    course=DIRECT_COURSE;
    uint8_t a=u,b=v;
    if(course==3){
        if(u>>8!=2 || v>>8!=2)return 0;
        if(a>=0x30 && a<0x34)return b>=0x20 && b<0x38 && ((m->speed[0]&0xff00) || (m->speed[0]&128));
        return a>=0xa0 && a<0xb0 && ((m->speed[1]&0xff00) || ((m->speed[1]&128) && b>=0x78 && b<0x7c));
    }
    if(course==5)return !(u>>8) && a>=0xa8 && a<0xac && !(v>>8) && b>=0x88 && b<0x98 && (uint8_t)depth<0x18;
    if(course || u>>8!=1 || v>>8!=1)return 0;
    if(a>=0xf0 && a<0xf4 && b>=0xa8 && b<0xc0)return (m->speed[0]&0xff00) || (m->speed[1]&128);
    if(a>=0x98 && a<0xa4 && b>=0x38 && b<0x5c){
        if(m->speed[0]>=64)m->speed[0]=63;
    }else if(!(a>=0xd0 && a<0xf0 && b>=0xa4 && b<0xa8))return 0;
    if(m->speed[1]>=128)m->speed[1]=127;
    return 0;
}

uint8_t MmMotionPhaseActive(uint8_t id,uint8_t phase){
    static const uint8_t start[21] PROGMEM={0,6,12,17,1,7,13,18,2,8,14,20,3,9,15,21,4,10,16,22,5};
    static const uint8_t end[21] PROGMEM={6,12,17,0,7,13,18,1,8,14,19,3,9,15,20,4,10,16,22,5,11};
    if(id>=21)return 1;
    uint8_t a=pgm_read_byte(start+id),b=pgm_read_byte(end+id);
    return b>=a?(phase<a || phase>=b):(phase>=b && phase<a);
}

uint8_t MmMotionPhaseTick(uint8_t phase,uint8_t frame){
    if((phase!=5 && phase!=11 && phase!=16 && phase!=22) || !(frame&31))++phase;
    return phase>=23?0:phase;
}

void MmVerticalGravity(MmVertical *v,uint8_t amount){
    if(v->negative){
        if(v->speed<amount){v->negative^=1;v->speed=0;}
        else v->speed-=amount;
    }else{
        v->speed+=amount;
        /* B1DD truncates the fraction at high byte >=3, retaining that byte. */
        if(v->speed>=0x300)v->speed&=0xff00;
    }
}

uint8_t MmVerticalPrepare(MmVertical *v,uint8_t actor,uint8_t grounded){
    if(actor>=2 || grounded){v->speed=0x400;v->negative=0;return 248;}
    if(v->negative){
        MmVerticalGravity(v,25);
        if(!v->negative)v->speed=(v->speed&0xff00)|240;
    }else MmVerticalGravity(v,10);
    return 253;
}

MmCoordinate MmVerticalIntegrate(const MmVertical *v,MmCoordinate depth){
    return (v->negative?depth-v->speed:depth+v->speed)&0xffffffUL;
}

typedef struct {
    uint8_t course,actor,grip,impulse,moving,eligible,goal;
} Contact;

static void Force(MmMotion *m,const Contact *c,uint8_t axis,uint8_t negative,uint8_t amount){
    MmMotionForce(m,axis,negative,amount,c->actor,c->grip,c->impulse);
}
static void Slope(MmMotion *m,const Contact *c,uint8_t axis,uint8_t negative,uint8_t amount){
    /* $E1F4/$E204/$E214/$E224: Silly reverses both gradient directions. */
    negative^=DIRECT_COURSE==4;
    if(!!(m->negative&(1u<<axis))==!!negative)amount>>=2;
    Force(m,c,axis,negative,amount);
}
static void Flat(MmMotion *m,const Contact *c){
    if(c->actor<2 && c->moving)return;
    if(c->actor>=2 || c->grip){MmMotionDrag(m,0,2);MmMotionDrag(m,1,2);}
}
static void BankSlope(MmMotion *m,const Contact *c,uint8_t axis,uint8_t negative,uint8_t amount){
    if(c->grip)MmMotionDrag(m,axis^1,1);
    /* Both native bank strengths (4 and16) have a fourfold Expert boost. */
    else if(DIRECT_COURSE==3)amount<<=2;
    Slope(m,c,axis,negative,amount);
}
static void Finish(MmMotion *m,Contact *c,uint8_t initial_drag){
    if(initial_drag)MmMotionDrag(m,1,8);
    uint8_t axis=DIRECT_COURSE?0:1;
    m->negative&=~(1u<<axis);MmMotionDrag(m,axis,3);
    if(c->eligible){
        c->goal=1;
        if(DIRECT_COURSE)m->speed[0]=0x140;
        else m->speed[1]=(m->speed[1]&255)|0x100;
    }
}

#ifdef MM_COMPACT_SURFACE_OPS
#if defined(__AVR__) && defined(MM_WORLD_FRONT_CODE)
#define MM_SURFACE_PROGRAM_STORAGE __attribute__((section(".progmem.gcc.mm_surface_program")))
#else
#define MM_SURFACE_PROGRAM_STORAGE PROGMEM
#endif
#include "surface_ops.inc"
#endif

uint8_t MmMotionSurface(MmMotion *motion,uint8_t course,uint8_t actor,uint8_t type,
                        uint8_t fallback_type,uint8_t grip,uint8_t impulse,
                        uint8_t phase,uint8_t moving_height,uint8_t eligible){
    course=DIRECT_COURSE;
    if(type&128)return 1;
    if(type==14 || type==15 || (type>=23 && type<=25)){
        if(fallback_type>=14)return 0;
        type=fallback_type;
    }
#ifdef MM_COMPACT_SURFACE_OPS
    /* Every supported type is proved before the first mutation. ROM-only
       scripts have no failure path; malformed requests still leave m intact. */
    if(type>=74)return 0;
    MmMotion *m=motion;
    Contact c={course,actor,grip,impulse,moving_height,eligible,0};
    uint8_t pc=pgm_read_byte(mm_surface_index+type),op;
    while((op=pgm_read_byte(mm_surface_ops+pc++))){
        uint8_t axis=op&1,kind=op&224;
        if(kind==32)Slope(m,&c,axis,(op>>1)&1,op&24);
        else if(kind==64)Force(m,&c,axis,(op>>1)&1,op&12);
        else if(kind==96)MmMotionDrag(m,axis,(op&31)>>1);
        else if(kind==128){
            if(!(op&2) || actor<2)BankSlope(m,&c,axis,0,op&20);
        }else if(kind==160)Finish(m,&c,op&1);
        else if(kind==192)Flat(m,&c);
        else if(op==0xe0){
            if(actor<2 && (phase&64))BankSlope(m,&c,0,0,16);
            else Flat(m,&c);
        }else if(op==0xe1){
            if(!course){MmMotionDrag(m,0,2);Finish(m,&c,1);}
            else{MmMotionDrag(m,1,6);Finish(m,&c,0);Flat(m,&c);}
        }else if(op==0xe2){
            if(!m->speed[0])Force(m,&c,0,!!(m->negative&1),8);
            if(!m->speed[1])Force(m,&c,1,!!(m->negative&2),8);
        }else if(actor>=2 || grip){
            MmMotionDrag(m,0,op==0xe3?4:2);MmMotionDrag(m,1,4);
        }
    }
    return c.goal+1;
#else
    MmMotion next=*motion;MmMotion *m=&next;
    Contact c={course,actor,grip,impulse,moving_height,eligible,0};
    switch(type){
    case 0:Slope(m,&c,0,0,8);Slope(m,&c,1,0,8);break;
    case 1:case 21:case 48:case 64:
        if(actor<2)BankSlope(m,&c,0,0,4);
        break;
    case 2:case 34:case 63:case 66:
        if(actor<2)BankSlope(m,&c,1,0,4);
        break;
    case 3:case 16:case 19:case 20:case 40:case 50:case 51:case 52:case 53:
    case 54:case 55:case 59:case 67:case 68:case 71:case 72:Flat(m,&c);break;
    case 4:case 31:case 41:case 42:case 44:case 45:case 46:case 47:case 49:case 58:
        BankSlope(m,&c,0,0,16);break;
    case 5:MmMotionDrag(m,1,1);Slope(m,&c,0,1,8);break;
    case 6:MmMotionDrag(m,1,1);Slope(m,&c,0,1,16);break;
    case 7:case 32:case 33:case 35:case 36:case 37:case 43:case 57:
        BankSlope(m,&c,1,0,16);break;
    case 8:case 56:case 69:MmMotionDrag(m,0,1);Slope(m,&c,1,1,8);break;
    case 9:case 70:MmMotionDrag(m,0,1);Slope(m,&c,1,1,16);break;
    case 10:Slope(m,&c,1,0,16);Slope(m,&c,0,0,16);break;
    case 11:Slope(m,&c,1,0,8);Slope(m,&c,0,0,8);break;
    case 12:Slope(m,&c,1,0,8);Slope(m,&c,0,1,8);break;
    case 13:Slope(m,&c,1,0,16);Slope(m,&c,0,1,16);break;
    case 17:case 18:
        if(actor<2 && (phase&64))BankSlope(m,&c,0,0,16);
        else Flat(m,&c);
        break;
    case 22:case 73:break;
    case 26:Force(m,&c,0,0,8);Finish(m,&c,1);BankSlope(m,&c,0,0,16);break;
    case 27:
        Force(m,&c,0,0,4);Finish(m,&c,1);
        if(actor<2)BankSlope(m,&c,0,0,4);
        break;
    case 28:
        if(!course){MmMotionDrag(m,0,2);Finish(m,&c,1);}
        else{MmMotionDrag(m,1,6);Finish(m,&c,0);Flat(m,&c);}
        break;
    case 29:Force(m,&c,0,1,4);Finish(m,&c,1);MmMotionDrag(m,1,1);Slope(m,&c,0,1,8);break;
    case 30:Force(m,&c,0,1,8);Finish(m,&c,1);MmMotionDrag(m,1,1);Slope(m,&c,0,1,16);break;
    case 38:Slope(m,&c,1,1,8);MmMotionDrag(m,0,8);break;
    case 39:Slope(m,&c,0,1,8);MmMotionDrag(m,1,8);break;
    case 60:if(actor>=2 || grip){MmMotionDrag(m,0,4);MmMotionDrag(m,1,4);}break;
    case 61:if(actor>=2 || grip){MmMotionDrag(m,0,2);MmMotionDrag(m,1,4);}break;
    case 62:
        /* $B32C enters the magnitude-add helpers without consulting signs. */
        if(!m->speed[0])Force(m,&c,0,!!(m->negative&1),8);
        if(!m->speed[1])Force(m,&c,1,!!(m->negative&2),8);
        break;
    case 65:MmMotionDrag(m,1,1);Slope(m,&c,0,1,16);break;
    default:return 0;
    }
    *motion=next;return c.goal?2:1;
#endif
}
