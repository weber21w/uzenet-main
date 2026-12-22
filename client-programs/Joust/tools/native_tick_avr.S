/* Tick coordination. Local input/score order and online Frame/NMI/Complete
 * order match C. Confirmed online inputs arrive directly in r18/r20.
 * Mapper private ABI: raw words r19:r18/r21:r20 -> InputState r22..r25.
 */
.section .text.joust_native_tick,"ax",@progbits
.global joust_native_tick
.type joust_native_tick,@function
joust_native_tick:
#if WITH_UZENET
    call JoustNet_Playing
    tst r24
    brne .Ltick_online
    rjmp .Ltick_local
.Ltick_online:
    call JoustNet_ReadInputs
    tst r24
    brne .Ltick_accepted
    ret
.Ltick_accepted:
    lds r24,joust_buttons
    com r24
    and r24,r18
    sts joust_pressed,r24
    lds r24,joust_buttons+1
    com r24
    and r24,r20
    sts joust_pressed+1,r24
    sts joust_buttons,r18
    sts joust_buttons+1,r20
    clr r19
    clr r21
    call JoustInput_MapWords
    sts joust_native_input,r22
    sts joust_native_input+1,r23
    sts joust_native_input+2,r24
    sts joust_native_input+3,r25
    call Frame
    call NmiProcessNormalGame
    jmp JoustNet_Complete
.Ltick_local:
#endif
    call UzeboxInput_ReadAndApply
#if WITH_UZENET
    call JoustScores_Observe
    call Frame
    jmp JoustScores_Observe
#else
    jmp Frame
#endif
.size joust_native_tick,.-joust_native_tick
