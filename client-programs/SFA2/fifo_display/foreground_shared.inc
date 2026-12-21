/* Exact foreground instruction sharing; IRQ/audio/SPI kernels untouched. */
.section .text.FrontendShared0,"ax",@progbits
.global FrontendShared0
.type FrontendShared0,@function
FrontendShared0:
    sts walk_load_bytes,r1
    sts walk_load_bytes+1,r1
    sts walk_load_bytes+2,r1
    sts walk_load_bytes+3,r1
    ret
.size FrontendShared0,.-FrontendShared0

.section .text.FrontendShared1,"ax",@progbits
.global FrontendShared1
.type FrontendShared1,@function
FrontendShared1:
    movw r20,r28
    subi r20,255
    sbci r21,255
    ldi r18,12
    clr r19
    call AudioRead
    ret
.size FrontendShared1,.-FrontendShared1

.section .text.FrontendShared2,"ax",@progbits
.global FrontendShared2
.type FrontendShared2,@function
FrontendShared2:
    sts hud_pending,r18
    lds r18,hud_sides
    or r18,r17
    sts hud_sides,r18
    ret
.size FrontendShared2,.-FrontendShared2

.section .text.FrontendShared3,"ax",@progbits
.global FrontendShared3
.type FrontendShared3,@function
FrontendShared3:
    sts capture_input_enabled,r1
    call AudioStop
    sts walk_ready,r1
    call MainBlank
    ldi r24,L_FIRST_RENDER_LINE
    clr r22
    call SetRenderingParameters
    ret
.size FrontendShared3,.-FrontendShared3

.section .text.FrontendShared4,"ax",@progbits
.global FrontendShared4
.type FrontendShared4,@function
FrontendShared4:
    lds r24,game_menu
    lds r25,game_prefight
    or r24,r25
    lds r25,game_prefight+1
    or r24,r25
    lds r25,game+GAME_ROUND_DELAY
    or r24,r25
    ret
.size FrontendShared4,.-FrontendShared4

.section .text.FrontendShared5,"ax",@progbits
.global FrontendShared5
.type FrontendShared5,@function
FrontendShared5:
    ldi r24,1
    clr r25
    call WaitVsync
    call NetworkPoll
    ret
.size FrontendShared5,.-FrontendShared5

.section .text.FrontendShared6,"ax",@progbits
.global FrontendShared6
.type FrontendShared6,@function
FrontendShared6:
    call AudioPtr_voice_request
    ldi r18,255
    st Z,r18
    call AudioPtr_voice_priority
    st Z,r1
    call AudioPtr_voice_ttl
    st Z,r1
    ret
.size FrontendShared6,.-FrontendShared6

.section .text.FrontendShared7,"ax",@progbits
.global FrontendShared7
.type FrontendShared7,@function
FrontendShared7:
    movw r22,r0
    clr r1
    clr r24
    clr r25
    ret
.size FrontendShared7,.-FrontendShared7

.section .text.FrontendShared8,"ax",@progbits
.global FrontendShared8
.type FrontendShared8,@function
FrontendShared8:
    sts boot_loaded,r18
    sts boot_loaded+1,r19
    sts boot_loaded+2,r20
    sts boot_loaded+3,r21
    ret
.size FrontendShared8,.-FrontendShared8

.section .text.FrontendShared9,"ax",@progbits
.global FrontendShared9
.type FrontendShared9,@function
FrontendShared9:
    clr r14
    ldi r16,100
    mov r15,r16
    clr r16
    clr r17
    call CopyDiskBank
    tst r24
    ret
.size FrontendShared9,.-FrontendShared9
