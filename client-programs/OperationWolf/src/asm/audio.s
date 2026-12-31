/* NES audio cue playback. Precomputed DDS deltas live in SPI RAM bank 1,
 * $a000..$dfff. All SPI work is foreground-only; VSYNC copies one prepared
 * frame. Simulation queues two ordered halfstep cues at each 30 Hz commit.
 * GPL-3.0-or-later. */
#include <avr/io.h>
.section .bss.wolf_audio,"aw",@nobits
.global wolf_audio_loaded,wolf_audio_ready,wolf_audio_request
.global wolf_audio_underruns,wolf_audio_frames,wolf_audio_frame
wolf_audio_loaded: .space 1
wolf_audio_ready: .space 1
wolf_audio_request: .space 1
wolf_audio_underruns: .space 1
wolf_audio_frames: .space 2
wolf_audio_frame: .space 16
audio_music: .space 1
audio_result: .space 1
audio_head: .space 1
audio_tail: .space 1
audio_queue: .space 4
/* Each stream: next offset, loop offset, remaining frames, active flag,
 * then 16-byte latched DDS frame. */
audio_streams: .space 44
.section .progmem.data
/* SMS events are mapped to equivalent NES cues. Menus/music have dedicated
 * NES entrypoints. Reserved SMS slots 8..15 are silent. */
audio_sms_map:
 .byte 0,33,34,35,36,37,38,2,0,0,0,0,0,0,0,0
 .byte 6,1,10,11,1,4,5,24,28,17,14,15,23,26,25,29,26
.section .text.wolf_audio,"ax",@progbits
.global WolfAudioTick,WolfAudioPump,WolfAudioRequest,WolfAudioCommit,WolfAudioMusic,WolfAudioPrime
/* Foreground transition handoff. While SD graphics/audio load, loaded=0
 * makes VSYNC mute without reading SPI or consuming stale prepared notes.
 * Publish a complete quiet frame before re-enabling the 60 Hz consumer. */
WolfAudioPrime:
 ldi r26,lo8(wolf_audio_frame)
 ldi r27,hi8(wolf_audio_frame)
 ldi r24,16
1:st X+,r1
 dec r24
 brne 1b
 ldi r24,96
 sts wolf_audio_frame+14,r24
 rcall WolfCoprocFlush
 rcall WolfCoprocFrame
 ldi r24,1
 sts wolf_audio_ready,r24
 sts wolf_audio_loaded,r24
 ret
WolfAudioRequest:
 sts wolf_audio_request,r24
 ret
WolfAudioCommit:
 lds r24,audio_head
 mov r30,r24
 andi r30,3
 ldi r31,0
 subi r30,lo8(-(audio_queue))
 sbci r31,hi8(-(audio_queue))
 lds r25,wolf_audio_request
 /* SMS critical warning requests occur every eight source ticks. The
  * longer NES warning uses a 16-field cadence; suppress alternate requests
  * cosmetically, preserving the original health and warning timer state. */
 cpi r25,27
 brne 3f
 lds r18,wolf_game+0x7c
 sbrc r18,3
 clr r25
3:
 st Z,r25
 sts wolf_audio_request,r1
 inc r24
 sts audio_head,r24
 ret
WolfAudioMusic:
 tst r24
 brne 1f
 sts audio_head,r1
 sts audio_tail,r1
 sts wolf_audio_request,r1
 sts audio_streams+27,r1
 sts audio_result,r1
1:
 inc r24
 sts audio_music,r24
 ret
/* Called by the existing VSYNC callback (normal AVR C ABI). */
WolfAudioTick:
 lds r24,wolf_audio_loaded
 tst r24
 breq .Lmute
 lds r24,wolf_audio_ready
 cpi r24,1
 breq .Ltick_copy
1:lds r24,wolf_audio_underruns
 inc r24
 sts wolf_audio_underruns,r24
 ret
.Lmute:
 cbi _SFR_IO_ADDR(GPIOR0),1
 sts wolf_audio_hot+2,r1
 sts wolf_audio_hot+6,r1
 sts wolf_audio_hot+10,r1
 sts wolf_audio_hot+11,r1
 ldi r24,96
 sts wolf_audio_hot+14,r24
 ret
.Ltick_copy:
 ldi r26,lo8(wolf_audio_frame)
 ldi r27,hi8(wolf_audio_frame)
 ldi r30,lo8(wolf_audio_hot)
 ldi r31,hi8(wolf_audio_hot)
 ldi r24,16
1:ld r25,X+
 st Z+,r25
 dec r24
 brne 1b
 lds r24,wolf_audio_hot+15
 .irp bit,0,1,2
 sbrs r24,\bit
 rjmp 2f
 sts ApuPulse1PhaseLo+(\bit*2),r1
 sts ApuPulse1PhaseLo+(\bit*2)+1,r1
2:
 .endr
 /* Register conversion uses SRAM/ROM only. Publish here, after the prior
  * transmission has finished, rather than waiting in foreground game work.
  * Nested HSYNC continues to run; no SPI access occurs in this callback. */
 rcall WolfCoprocFrame
 rcall WolfCoprocTick
 sts wolf_audio_ready,r1
 lds r24,wolf_audio_frames
 lds r25,wolf_audio_frames+1
 adiw r24,1
 sts wolf_audio_frames,r24
 sts wolf_audio_frames+1,r25
 ret
/* Initialize a stream Y from a NES cue r24. Table offsets are relative to
 * the audio base; zero cue disables the stream. */
.Lcue:
 std Y+4,r1
 std Y+5,r24
 tst r24
 breq .Lcue_done
 lsl r24
 lsl r24
 ldi r30,lo8(wolf_audio_table)
 ldi r31,hi8(wolf_audio_table)
 add r30,r24
 adc r31,r1
 ldi r25,4
 movw r26,r28
1:lpm r24,Z+
 st X+,r24
 dec r25
 brne 1b
.Lcue_done:
 ret
/* Advance one delta/RLE stream. Uses work+32..50 as a read-ahead buffer.
 * The 19-byte read fits the maximum packet; data has a padded 64-byte tail.
 * Y identifies the stream; caller preserves it. */
.Ladvance:
 std Y+21,r1
 ldd r24,Y+5
 tst r24
 breq .Lsilent
 ldd r24,Y+4
 tst r24
 breq .Lpacket
 dec r24
 std Y+4,r24
 ret
.Lpacket:
 ldd r22,Y+0
 ldd r23,Y+1
 movw r16,r22
 subi r23,96 /* +$a000 */
 ldi r24,1
 ldi r20,lo8(work+32)
 ldi r21,hi8(work+32)
 ldi r18,19
 clr r19
 /* The foreground caller already waits outside the scanout bus window. */
 ldi r25,1
 sts video_busy,r25
 call SpiRamReadInto
 sts video_busy,r1
 lds r24,work+32
 tst r24
 brne .Ldelta
 ldd r16,Y+2
 ldd r17,Y+3
 cpi r17,255
 breq .Lend
 std Y+0,r16
 std Y+1,r17
 rjmp .Lpacket
.Lend:
 std Y+5,r1
.Lsilent:
 ldi r24,255
 std Y+8,r24
 std Y+12,r24
 std Y+17,r24
 std Y+20,r24
 ldi r24,254
 std Y+16,r24
 ret
.Ldelta:
 dec r24
 std Y+4,r24
 lds r18,work+33
 lds r19,work+34
 ldi r26,lo8(work+35)
 ldi r27,hi8(work+35)
 movw r30,r28
 adiw r30,6
 ldi r20,16
1:lsr r19
 ror r18
 brcc 2f
 ld r24,X+
 st Z,r24
 inc r16
 brne 2f
 inc r17
2:adiw r30,1
 dec r20
 brne 1b
 subi r16,-3
 sbci r17,-1
 std Y+0,r16
 std Y+1,r17
 ret
WolfAudioPump:
 lds r24,wolf_audio_loaded
 tst r24
 brne 1f
 ret
1:
 lds r24,wolf_audio_ready
 tst r24
 breq 1f
 ret
1:
 lds r24,video_ready
 tst r24
 breq .Lpump_safe
 lds r24,sync_phase
 tst r24
 breq .Lpump_safe
 lds r24,sync_pulse
 cpi r24,37
 brlo .Lpump_safe
 cpi r24,207
 brsh .Lpump_safe
 ret
.Lpump_safe:
 push r16
 push r17
 push r28
 push r29
 ldi r28,lo8(audio_streams)
 ldi r29,hi8(audio_streams)
 lds r24,wolf_game+64
 lds r25,audio_result
 cp r24,r25
 breq 1f
 sts audio_result,r24
 tst r24
 breq 1f
 ldi r25,37 /* failure cue36 +1 */
 cpi r24,1
 brne 2f
 ldi r25,36 /* victory35 +1 */
 lds r24,wolf_game+258
 cpi r24,5
 brne 2f
 ldi r25,39 /* ending38 +1 */
2:sts audio_music,r25
1:lds r24,audio_music
 tst r24
 breq 1f
 dec r24
 rcall .Lcue
 sts audio_music,r1
1:rcall .Ladvance
 adiw r28,22
 lds r24,audio_head
 lds r25,audio_tail
 cp r24,r25
 breq 2f
 mov r30,r25
 andi r30,3
 ldi r31,0
 subi r30,lo8(-(audio_queue))
 sbci r31,hi8(-(audio_queue))
 ld r24,Z
 inc r25
 sts audio_tail,r25
 tst r24
 breq 2f
 cpi r24,33
 brsh 2f
 ldi r30,lo8(audio_sms_map)
 ldi r31,hi8(audio_sms_map)
 add r30,r24
 adc r31,r1
 lpm r24,Z
 rcall .Lcue
2:rcall .Ladvance
 /* Copy base music frame. */
 ldi r26,lo8(audio_streams+6)
 ldi r27,hi8(audio_streams+6)
 ldi r30,lo8(wolf_audio_frame)
 ldi r31,hi8(wolf_audio_frame)
 ldi r24,16
1:ld r25,X+
 st Z+,r25
 dec r24
 brne 1b
 /* Overlay claimed SFX channels, otherwise retain the music channel. */
 .irp spec,0,4,8,11,14
 .if \spec==0 || \spec==4
 .set gate,\spec+2
 .set count,4
 .set inactive,255
 .elseif \spec==8
 .set gate,10
 .set count,3
 .set inactive,254
 .elseif \spec==11
 .set gate,11
 .set count,3
 .set inactive,255
 .else
 .set gate,14
 .set count,1
 .set inactive,255
 .endif
 ldd r24,Y+6+gate
 cpi r24,inactive
 breq 2f
 movw r26,r28
 adiw r26,6+\spec
 ldi r30,lo8(wolf_audio_frame+\spec)
 ldi r31,hi8(wolf_audio_frame+\spec)
 ldi r24,count
1:ld r25,X+
 st Z+,r25
 dec r24
 brne 1b
2:
 .endr
 /* Normalize unclaimed gates to silence. */
 .irp gate,2,6,11,14
 lds r24,wolf_audio_frame+\gate
 cpi r24,255
 brne 1f
 .if \gate==14
 ldi r24,96
 .else
 clr r24
 .endif
 sts wolf_audio_frame+\gate,r24
1:
 .endr
 lds r24,wolf_audio_frame+10
 cpi r24,254
 brne 1f
 sts wolf_audio_frame+10,r1
1:ldd r24,Y+21
 lds r25,wolf_audio_frame+15
 /* Music note resets must not restart an SFX oscillator. */
 .irp bit,0,1,2
 .if \bit==2
 ldd r18,Y+16
 cpi r18,254
 .else
 ldd r18,Y+8+(\bit*4)
 cpi r18,255
 .endif
 breq 2f
 andi r25,255-(1<<\bit)
2:
 .endr
 or r24,r25
 sts wolf_audio_frame+15,r24
 ldi r24,1
 sts wolf_audio_ready,r24
 pop r29
 pop r28
 pop r17
 pop r16
.Lpump_done:
 ret
