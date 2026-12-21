/* Complete SID foreground producer, AVR-GCC ABI. Preserve the C oracle's
 * SD retry/reentry gates, 96-byte disk staging, 32-sample synth batches,
 * half-byte packing and head-last publication. Interrupts remain enabled.
 * No shared graphics scratch or additional SRAM is used.
 * Persistent work: r2 PCM head, r3 free bytes, r4 chunk/packet count,
 * r5 produced bytes, r17:r16 packet mask, Y parameter cursor. */
#include "compositor_layout.inc"
.section .text.AudioRefillMusic,"ax",@progbits
.global AudioRefillMusic
.type AudioRefillMusic,@function
AudioRefillMusic:
 lds r18,barbSidEnabled
 tst r18
 breq .Lmusic_return
 lds r18,barbSidBusy
 tst r18
 brne .Lmusic_return
 lds r18,barbSidFault
 tst r18
 brne .Lmusic_return
 lds r18,spiram_adpcm_music_active
 tst r18
 breq .Lmusic_work
 lds r18,audio_music_head
 lds r19,audio_music_tail
 sub r18,r19
 brcc 1f
 subi r18,lo8(-192)
1:
 cpi r18,160
 brlo .Lmusic_work
.Lmusic_return:
 ret
.Lmusic_work:
 .irp reg,2,3,4,5,16,17,28,29
 push r\reg
 .endr
 lds r18,barbSidDiskBusy
 tst r18
 breq 1f
 rjmp .Lmusic_synth
1:
 lds r24,barbSidTail
 lds r25,barbSidTail+1
 sbiw r24,1
 lds r18,barbSidHead
 lds r19,barbSidHead+1
 sub r24,r18
 sbc r25,r19
 andi r25,3
 cpi r24,96
 cpc r25,r1
 brsh 1f
 rjmp .Lmusic_synth
1:
 ldi r18,1
 sts barbSidDiskBusy,r18
 lds r18,barbSidFilePos
 lds r19,barbSidFilePos+1
 lds r20,barbSidFilePos+2
 lds r21,barbSidFilePos+3
 lds r22,barbSidFileEnd
 lds r23,barbSidFileEnd+1
 lds r24,barbSidFileEnd+2
 lds r25,barbSidFileEnd+3
 cp r18,r22
 cpc r19,r23
 cpc r20,r24
 cpc r21,r25
 brne 1f
 lds r18,barbSidFileLoop
 lds r19,barbSidFileLoop+1
 lds r20,barbSidFileLoop+2
 lds r21,barbSidFileLoop+3
 sts barbSidFilePos,r18
 sts barbSidFilePos+1,r19
 sts barbSidFilePos+2,r20
 sts barbSidFilePos+3,r21
1:
 sub r22,r18
 sbc r23,r19
 sbc r24,r20
 sbc r25,r21
 ldi r18,96
 cpi r22,97
 cpc r23,r1
 cpc r24,r1
 cpc r25,r1
 brsh 1f
 mov r18,r22
1:
 clr r24
 ldi r25,4
 lds r20,barbSidHead
 lds r21,barbSidHead+1
 sub r24,r20
 sbc r25,r21
 tst r25
 brne 1f
 cp r18,r24
 brlo 1f
 mov r18,r24
1:
 mov r4,r18
 lds r22,barbSidFilePos
 lds r23,barbSidFilePos+1
 lds r24,barbSidFilePos+2
 lds r25,barbSidFilePos+3
 subi r22,lo8(-BARB_SID_FILE_OFFSET)
 sbci r23,hi8(-BARB_SID_FILE_OFFSET)
 sbci r24,hlo8(-BARB_SID_FILE_OFFSET)
 sbci r25,hhi8(-BARB_SID_FILE_OFFSET)
 ldi r20,lo8(barbSidDisk)
 ldi r21,hi8(barbSidDisk)
 call SidDiskRead
 tst r24
 breq .Lmusic_disk_done
 mov r24,r4
 clr r25
 call AudioBusWait
 ldi r18,1
 sts walk_busy,r18
 lds r22,barbSidHead
 lds r23,barbSidHead+1
 subi r22,lo8(-BARB_SID_SPI_A)
 sbci r23,hi8(-BARB_SID_SPI_A)
 ldi r24,(BARB_SID_SPI_A >> 16)
 ldi r20,lo8(barbSidDisk)
 ldi r21,hi8(barbSidDisk)
 mov r18,r4
 clr r19
 call SpiRamWriteFrom
 /* The private kernel releases walk_busy after raising chip select. */
 lds r24,barbSidHead
 lds r25,barbSidHead+1
 add r24,r4
 adc r25,r1
 andi r25,3
 sts barbSidHead,r24
 sts barbSidHead+1,r25
 lds r18,barbSidFilePos
 lds r19,barbSidFilePos+1
 lds r20,barbSidFilePos+2
 lds r21,barbSidFilePos+3
 add r18,r4
 adc r19,r1
 adc r20,r1
 adc r21,r1
 sts barbSidFilePos,r18
 sts barbSidFilePos+1,r19
 sts barbSidFilePos+2,r20
 sts barbSidFilePos+3,r21
.Lmusic_disk_done:
 sts barbSidDiskBusy,r1
.Lmusic_synth:
 ldi r18,1
 sts barbSidBusy,r18
 lds r18,spiram_adpcm_music_active
 tst r18
 brne .Lmusic_pcm
 lds r24,barbSidHead
 lds r25,barbSidHead+1
 lds r18,barbSidTail
 lds r19,barbSidTail+1
 sub r24,r18
 sbc r25,r19
 andi r25,3
 cpi r25,2
 brsh .Lmusic_pcm
 rjmp .Lmusic_done
.Lmusic_pcm:
 lds r2,audio_music_head
 lds r18,audio_music_tail
 sub r18,r2
 brcc 1f
 subi r18,lo8(-192)
1:
 /* Equal head/tail means an empty queue with 191 bytes available. */
 brne 1f
 ldi r18,192
1:
 dec r18
 mov r3,r18
.Lmusic_more:
 tst r3
 brne 1f
 rjmp .Lmusic_activate
1:
 lds r24,barbSidRemaining
 lds r25,barbSidRemaining+1
 or r24,r25
 breq .Lpacket_header
 rjmp .Lmusic_chunk
.Lpacket_header:
 call SidRead
 mov r16,r24
 call SidRead
 sts barbSidRemaining,r16
 sts barbSidRemaining+1,r24
 call SidRead
 mov r16,r24
 call SidRead
 mov r17,r24
 lds r18,barbSidFault
 tst r18
 breq 1f
 rjmp .Lmusic_activate
1:
 lds r24,barbSidRemaining
 lds r25,barbSidRemaining+1
 or r24,r25
 brne .Lpacket_parameters
 lds r24,sidLoops
 lds r25,sidLoops+1
 adiw r24,1
 sts sidLoops,r24
 sts sidLoops+1,r25
 rjmp .Lpacket_header
.Lpacket_parameters:
 ldi r28,lo8(sidParameters)
 ldi r29,hi8(sidParameters)
 ldi r18,15
 mov r4,r18
.Lpacket_parameter:
 sbrs r16,0
 rjmp 1f
 call SidRead
 st Y,r24
1:
 lsr r17
 ror r16
 adiw r28,1
 dec r4
 brne .Lpacket_parameter
 lds r24,sidPackets
 lds r25,sidPackets+1
 adiw r24,1
 sts sidPackets,r24
 sts sidPackets+1,r25
 lds r18,barbSidFault
 tst r18
 breq .Lmusic_chunk
 rjmp .Lmusic_activate
.Lmusic_chunk:
 lds r18,barbSidRemaining
 lds r19,barbSidRemaining+1
 tst r19
 brne 1f
 cpi r18,33
 brlo 2f
1:
 ldi r18,32
2:
 /* n <= 32: each byte limit only needs arithmetic when it is < 17. */
 lds r20,sidHalf
 mov r19,r3
 cpi r19,17
 brsh 1f
 lsl r19
 sub r19,r20
 cp r18,r19
 brlo 1f
 mov r18,r19
1:
 ldi r19,192
 sub r19,r2
 cpi r19,17
 brsh 1f
 lsl r19
 sub r19,r20
 cp r18,r19
 brlo 1f
 mov r18,r19
1:
 mov r4,r18
 add r18,r20
 lsr r18
 mov r5,r18
 ldi r24,lo8(audio_music_ring)
 ldi r25,hi8(audio_music_ring)
 add r24,r2
 adc r25,r1
 mov r22,r4
 call SidRender
 lds r24,barbSidRemaining
 lds r25,barbSidRemaining+1
 sub r24,r4
 sbc r25,r1
 sts barbSidRemaining,r24
 sts barbSidRemaining+1,r25
 add r2,r5
 ldi r18,192
 cp r2,r18
 brne 1f
 clr r2
1:
 sts audio_music_head,r2
 sub r3,r5
 rjmp .Lmusic_more
.Lmusic_activate:
 lds r18,barbSidFault
 tst r18
 brne .Lmusic_done
 lds r18,spiram_adpcm_music_active
 tst r18
 brne .Lmusic_done
 ldi r18,0x88
 out 0x1e,r18
 ldi r18,128
 sts spiram_adpcm_music_accumulator,r18
 ldi r18,BARB_AUDIO_MUSIC_GAIN
 sts spiram_adpcm_music_volume,r18
 ldi r18,1
 sts spiram_adpcm_music_active,r18
.Lmusic_done:
 sts barbSidBusy,r1
 .irp reg,29,28,17,16,5,4,3,2
 pop r\reg
 .endr
 ret
.size AudioRefillMusic,.-AudioRefillMusic
