/* Two-bytes-a-line UART service and the live music demultiplexer.
 *
 * The portable reference is audio/jnb_stream.h; tests/run_stream_asm.py runs
 * this file's linked code against it and checks that every path through the
 * slot takes JNB_SLOT clocks, CALL and RET included. Clocks are noted from the
 * start of the RCALL.
 *
 * One slot takes a received byte if there is one, else sends one. GPIOR2 holds
 * the word offset of the current state's handler from jnb_rx_raw. r16-r18 and Z
 * are free, r0 is not. */
.equ JNB_SLOT,46
.equ JNB_S_NET,5      /* also JNB_RX_NET in audio/JnbAudio.h, m18_frame.S */
.equ JNB_S_FIRST,32
.equ JNB_S_FRAME,81
.equ JNB_S_TYPE,89
.equ JNB_S_LEN,96
.equ JNB_S_H1,103
.equ JNB_S_H2,108
.equ JNB_S_H3,113
.equ JNB_S_H4,118
.equ JNB_S_SKIP,123
.equ JNB_S_PCM,130
.equ JNB_LEFT,_SFR_IO_ADDR(EEDR)   /* reply bytes still to come */
.equ JNB_DUE,_SFR_IO_ADDR(EEARL)   /* ring position once all asked for is here */
.equ JNB_STEP,_SFR_MEM_ADDR(TWBR)  /* 0-5: next request byte; else idle count */

jnb_uart_slot:                          /* 3 */
    lds r16,_SFR_MEM_ADDR(UCSR0A)       /* 5 */
    sbrs r16,RXC0                       /* 7 */
    rjmp .Ljnb_tx                       /* 8 */
    in ZL,_SFR_IO_ADDR(GPIOR2)          /* 8 */
    ldi ZH,0                            /* 9 */
    subi ZL,pm_lo8(-(jnb_rx_raw))       /* 10 */
    sbci ZH,pm_hi8(-(jnb_rx_raw))       /* 11 */
    ijmp                                /* 13 */

/* Store r16 for the network code, from clock 22. When the buffer is full the
 * frame is skipped to its end: updates repeat and requests are retried, but
 * holding the module back with PA7 would hold the music back too. */
.macro JNB_RX_STORE
    lds r18,uart_rx_head                /* 24 */
    mov ZL,r18                          /* 25 */
    ldi ZH,0                            /* 26 */
    subi ZL,lo8(-(uart_rx_buf))         /* 27 */
    sbci ZH,hi8(-(uart_rx_buf))         /* 28 */
    st Z,r16                            /* 30: the free slot, even when full */
    inc r18                             /* 31 */
    andi r18,(UART_RX_BUFFER_SIZE-1)    /* 32 */
    lds r17,uart_rx_tail                /* 34 */
    cp r17,r18                          /* 35 */
    breq .Ljnb_rx_full                  /* 36 / 37 */
    sts uart_rx_head,r18                /* 38 */
    rjmp .Ljnb_slot_40                  /* 40 */
.endm
/* Between frames, and right after a delimiter: only here can music start. */
.macro JNB_RX_OUTSIDE OTHER
    lds r16,_SFR_MEM_ADDR(UDR0)         /* 15 */
    cpi r16,0xa6                        /* 16 */
    breq .Ljnb_rx_music                 /* 17 / 18 */
    ldi r17,\OTHER             /* 18 */
    cpi r16,0x7e                        /* 19 */
    brne .+2                            /* 20 / 21 */
    ldi r17,JNB_S_FIRST       /* 21 */
    out _SFR_IO_ADDR(GPIOR2),r17        /* 22 */
    JNB_RX_STORE
.endm
.macro JNB_RX_SKIP NEXT
    lds r16,_SFR_MEM_ADDR(UDR0)         /* 15 */
    lpm ZL,Z                            /* 18 */
    ldi r17,\NEXT              /* 19 */
    rjmp .Ljnb_rx_set                   /* 21 */
.endm

.global jnb_rx_raw
.global jnb_rx_net
.global jnb_rx_first
.global jnb_rx_frame
.global jnb_rx_type
.global jnb_rx_len
.global jnb_rx_skip
.global jnb_rx_pcm
jnb_rx_raw:
    lds r16,_SFR_MEM_ADDR(UDR0)         /* 15 */
    lpm ZL,Z                            /* 18 */
    rjmp .                              /* 20 */
    rjmp .Ljnb_rx_keep                  /* 22 */
jnb_rx_net:
    JNB_RX_OUTSIDE JNB_S_NET
.Ljnb_rx_music:                         /* 18 */
    ldi r17,JNB_S_TYPE        /* 19 */
    rjmp .Ljnb_rx_set                   /* 21 */
jnb_rx_first:
    JNB_RX_OUTSIDE JNB_S_FRAME
.Ljnb_rx_keep:                          /* 22 */
    JNB_RX_STORE
.Ljnb_rx_full:                          /* 37 */
    in r17,_SFR_IO_ADDR(GPIOR2)         /* 38 */
    cpi r17,JNB_S_FIRST                 /* 39 */
    brlo 1f                             /* 40 / 41: not inside a frame */
    ldi r17,JNB_S_SKIP                  /* 41 */
    out _SFR_IO_ADDR(GPIOR2),r17        /* 42 */
    ret                                 /* 46 */
1:  nop                                 /* 42 */
    ret                                 /* 46 */
jnb_rx_frame:
    lds r16,_SFR_MEM_ADDR(UDR0)         /* 15 */
    ldi r17,JNB_S_FRAME       /* 16 */
    cpi r16,0x7e                        /* 17 */
    brne .+2                            /* 18 / 19 */
    ldi r17,JNB_S_NET         /* 19 */
    out _SFR_IO_ADDR(GPIOR2),r17        /* 20 */
    rjmp .Ljnb_rx_keep                  /* 22 */
jnb_rx_type:
    lds r16,_SFR_MEM_ADDR(UDR0)         /* 15 */
    ldi r17,JNB_S_NET         /* 16 */
    cpi r16,0xf0                        /* 17 */
    brne .+2                            /* 18 / 19 */
    ldi r17,JNB_S_LEN         /* 19 */
    rjmp .Ljnb_rx_set                   /* 21 */
jnb_rx_len:
    lds r16,_SFR_MEM_ADDR(UDR0)         /* 15 */
    subi r16,4                          /* 16 */
    out JNB_LEFT,r16                    /* 17 */
    nop                                 /* 18 */
    ldi r17,JNB_S_H1          /* 19 */
    rjmp .Ljnb_rx_set                   /* 21 */
jnb_rx_h1:
    JNB_RX_SKIP JNB_S_H2
jnb_rx_h2:
    JNB_RX_SKIP JNB_S_H3
jnb_rx_h3:
    JNB_RX_SKIP JNB_S_H4
jnb_rx_h4:
    JNB_RX_SKIP JNB_S_PCM
jnb_rx_skip:
    lds r16,_SFR_MEM_ADDR(UDR0)         /* 15 */
    ldi r17,JNB_S_SKIP        /* 16 */
    cpi r16,0x7e                        /* 17 */
    brne .+2                            /* 18 / 19 */
    ldi r17,JNB_S_NET         /* 19 */
    rjmp .Ljnb_rx_set                   /* 21 */
jnb_rx_pcm:
    lds r16,_SFR_MEM_ADDR(UDR0)         /* 15 */
    lds r17,jnb_audio_write             /* 17 */
    mov ZL,r17                          /* 18 */
    ldi ZH,hi8(jnb_audio_ring)          /* 19: page aligned */
    rjmp .                              /* 21 */
    st Z,r16                            /* 23 */
    inc r17                             /* 24 */
    in r18,_SFR_IO_ADDR(GPIOR0)         /* 25 */
    cpse r17,r18                        /* 26 / 28: never overtake the player */
    sts jnb_audio_write,r17             /* 28 */
    in r17,JNB_LEFT                     /* 29 */
    dec r17                             /* 30 */
    out JNB_LEFT,r17                    /* 31 */
    ldi r18,JNB_S_NET                   /* 32 */
    brne .+2                            /* 33 / 34 */
    out _SFR_IO_ADDR(GPIOR2),r18        /* 34 */
    inc ZL                              /* 35 */
    brne 1f                             /* 36 / 37 */
    lds r17,jnb_audio_wraps             /* 38 */
    inc r17                             /* 39 */
    sts jnb_audio_wraps,r17             /* 41 */
    nop                                 /* 42 */
    ret                                 /* 46 */
1:  rjmp .Ljnb_slot_39                  /* 39 */

.Ljnb_rx_set:                           /* 21 */
    out _SFR_IO_ADDR(GPIOR2),r17        /* 22 */
    rjmp .Ljnb_slot_24                  /* 24 */

.Ljnb_ask_byte:                         /* 15 */
    mov ZL,r18                          /* 16 */
    ldi ZH,0                            /* 17 */
    subi ZL,lo8(-(jnb_ask))             /* 18 */
    sbci ZH,hi8(-(jnb_ask))             /* 19 */
    lpm r16,Z                           /* 22 */
    cpi r18,2                           /* 23 */
    brne 1f                             /* 24 / 25 */
    in r16,_SFR_IO_ADDR(GPIOR0)         /* 25 */
    in r17,JNB_DUE                      /* 26 */
    sub r16,r17                         /* 27 */
    dec r16                             /* 28 */
    cpi r16,247                         /* 29 */
    brlo .+2                            /* 30 / 31 */
    ldi r16,247                         /* 31 */
    add r17,r16                         /* 32 */
    out JNB_DUE,r17                     /* 33 */
    rjmp 2f                             /* 35 */
1:  lpm ZL,Z                            /* 28 */
    lpm ZL,Z                            /* 31 */
    lpm ZL,Z                            /* 34 */
    nop                                 /* 35 */
2:  sts _SFR_MEM_ADDR(UDR0),r16         /* 37 */
    inc r18                             /* 38 */
    sts JNB_STEP,r18                    /* 40 */
.Ljnb_slot_40:
    rjmp .                              /* 42 */
    ret                                 /* 46 */
jnb_ask:
    .byte 0x7a,4,0,0,0xff,0             /* APU_RENDER after its A6; count third */

.Ljnb_tx:                               /* 8 */
    sbrs r16,UDRE0                      /* 10 */
    rjmp .Ljnb_slot_11                  /* 11 */
    lds r18,JNB_STEP                    /* 12 */
    cpi r18,6                           /* 13 */
    brlo .Ljnb_ask_byte                 /* 14 / 15 */
    lds r16,uart_tx_tail                /* 16 */
    lds r17,uart_tx_head                /* 18 */
    cp r17,r16                          /* 19 */
    brne .Ljnb_tx_byte                  /* 20 / 21 */

    /* Idle: ask for music if there is room and the last request is nearly
     * served. Counting past 255 instead means the answer was lost. */
    lds r16,jnb_tx_busy                 /* 22 */
    tst r16                             /* 23 */
    brne .Ljnb_slot_25                  /* 24 / 25 */
    in r16,_SFR_IO_ADDR(GPIOR0)         /* 25 */
    in r17,JNB_DUE                      /* 26 */
    sub r16,r17                         /* 27 */
    dec r16                             /* 28 */
    cpi r16,32                          /* 29 */
    brlo .Ljnb_slot_31                  /* 30 / 31 */
    lds r16,jnb_audio_write             /* 32 */
    sub r17,r16                         /* 33 */
    cpi r17,48                          /* 34 */
    brsh .Ljnb_ask_wait                 /* 35 / 36 */
    ldi r16,0xa6                        /* 36 */
    sts _SFR_MEM_ADDR(UDR0),r16         /* 38 */
    ldi r16,0                           /* 39 */
    sts JNB_STEP,r16                    /* 41 */
    nop                                 /* 42 */
    ret                                 /* 46 */
.Ljnb_ask_wait:                         /* 36 */
    nop                                 /* 37 */
    inc r18                             /* 38 */
    brne 1f                             /* 39 / 40 */
    out JNB_DUE,r16                     /* 40 */
    ldi r16,JNB_S_NET                   /* 41 */
    out _SFR_IO_ADDR(GPIOR2),r16        /* 42 */
    ret                                 /* 46 */
1:  sts JNB_STEP,r18                    /* 42 */
    ret                                 /* 46 */

.Ljnb_tx_byte:                          /* 21 */
    mov ZL,r16                          /* 22 */
    ldi ZH,0                            /* 23 */
    subi ZL,lo8(-(uart_tx_buf))         /* 24 */
    sbci ZH,hi8(-(uart_tx_buf))         /* 25 */
    ld r17,Z                            /* 27 */
    sts _SFR_MEM_ADDR(UDR0),r17         /* 29 */
    inc r16                             /* 30 */
    andi r16,(UART_TX_BUFFER_SIZE-1)    /* 31 */
    sts uart_tx_tail,r16                /* 33 */
    lpm ZL,Z                            /* 36 */
    rjmp .Ljnb_slot_38                  /* 38 */

/* Rest of a slot, entered at the clock in the name. */
.Ljnb_slot_11:
    lpm ZL,Z                            /* 14 */
    lpm ZL,Z                            /* 17 */
    lpm ZL,Z                            /* 20 */
    rjmp .                              /* 22 */
    rjmp .                              /* 24 */
.Ljnb_slot_24:
    nop                                 /* 25 */
.Ljnb_slot_25:
    lpm ZL,Z                            /* 28 */
    lpm ZL,Z                            /* 31 */
.Ljnb_slot_31:
    lpm ZL,Z                            /* 34 */
    lpm ZL,Z                            /* 37 */
    nop                                 /* 38 */
.Ljnb_slot_38:
    nop                                 /* 39 */
.Ljnb_slot_39:
    lpm ZL,Z                            /* 42 */
    ret                                 /* 46 */
