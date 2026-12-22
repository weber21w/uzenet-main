/* Shared compile-time field selection. r0 and T are scratch; Z and the source
 * value survive stores. Nonpacked fields retain their original LD/ST path. */
.macro JP_OFFSET offset
    .set .JPoffset,\offset
#ifdef JO_FootstepPackedFlags
    .if (\offset)==0x4005
    .set .JPoffset,JO_FootstepPackedFlags
    .endif
#endif
#if JOUST_PACKED_BIRD_FLAGS
    .if (\offset)>=0x4000 && (\offset)<=0x4004
    .set .JPoffset,JO_ObjectPackedFlags
    .endif
#endif
.endm
.macro JP_LOAD reg,offset
    ld \reg,Z
#ifdef JO_FootstepPackedFlags
    .if (\offset)==0x4005
    swap \reg
    lsr \reg
    andi \reg,7
    .endif
#endif
#if JOUST_PACKED_BIRD_FLAGS
    .if (\offset)>=0x4000 && (\offset)<=0x4004
    .if (\offset)<=0x4002
    bst \reg,(\offset)-0x4000
    clr \reg
    bld \reg,0
    .else
    .set .JPbit,3+2*((\offset)-0x4003)
    bst \reg,.JPbit
    andi \reg,1<<(.JPbit+1)
    breq .JPpositive\@
    ser \reg
    rjmp .JPdecoded\@
.JPpositive\@:
    clr \reg
    bld \reg,0
.JPdecoded\@:
    .endif
    .endif
#endif
.endm
.macro JP_STORE reg,offset
#ifdef JO_FootstepPackedFlags
    .if (\offset)==0x4005
    ld r0,Z
    bst \reg,0
    bld r0,5
    bst \reg,1
    bld r0,6
    bst \reg,2
    bld r0,7
    st Z,r0
    .else
#endif
#if JOUST_PACKED_BIRD_FLAGS
    .if (\offset)>=0x4000 && (\offset)<=0x4004
    .set .JPbit,(\offset)-0x4000
    .if (\offset)>=0x4003
    .set .JPbit,3+2*((\offset)-0x4003)
    .endif
    bst \reg,0
    ld r0,Z
    bld r0,.JPbit
    .if (\offset)>=0x4003
    bst \reg,7
    bld r0,.JPbit+1
    .endif
    st Z,r0
    .else
    st Z,\reg
    .endif
#else
    st Z,\reg
#endif
#ifdef JO_FootstepPackedFlags
    .endif
#endif
.endm
