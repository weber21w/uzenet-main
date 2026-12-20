/* One-row prefetch jobs run only after scene composition, while awaiting the
 * next presentation. Never start a job at/after the drawing deadline, or close
 * to the visible raster. Pending column/band commits retain the old protocol.
 * GPL-3.0-or-later. */
.section .text.stream_spare,"ax",@progbits
.type stream_spare,@function
stream_spare:
    in r0,__SREG__
    cli
    lds r24,jungle_fields
    lds r25,jungle_fields+1
    out __SREG__,r0
    lds r18,last_present
    lds r19,last_present+1
    sub r24,r18
    sbc r25,r19
    lds r18,jungle_draw_period
    cp r24,r18
    cpc r25,r1
    brlo .Lstream_before_deadline
    ret
.Lstream_before_deadline:
    lds r24,sync_phase
    tst r24
    breq .Lstream_slot
    lds r24,sync_pulse
    cpi r24,8
    brlo .Lstream_slot
    cpi r24,236
    brsh .Lstream_slot
    ret
.Lstream_slot:
    lds r24,jungle_stream_column
    cpi r24,104
    brlo .Lstream_level
    ret
.Lstream_level:
    lds r20,jungle_stream_row
    tst r20
    brne .Lstream_work
    lds r22,last_window_camera
    lds r23,last_window_camera+1
.rept 5
    lsr r23
    ror r22
.endr
    subi r22,-23
    cp r24,r22
    brlo .Lstream_needed
    ret
.Lstream_needed:
    lds r18,jungle_stream_slot
    ldi r30,lo8(window_columns)
    ldi r31,hi8(window_columns)
    add r30,r18
    adc r31,r1
    ld r22,Z
    inc r22
    clr r23
.rept 5
    lsl r22
    rol r23
.endr
    lds r18,front_camera_world
    lds r19,front_camera_world+1
    cp r18,r22
    cpc r19,r23
    brsh .Lstream_work
    lds r18,jungle_stream_unsafe
    inc r18
    sts jungle_stream_unsafe,r18
    ret
.Lstream_work:
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    mov r16,r24
    lds r17,jungle_stream_row
    lds r14,jungle_stream_slot
    mov r12,r14
    lsl r12
    lsl r12
    lsl r12
    mov r18,r17
    swap r18
    andi r18,15
    ldi r19,104
    mul r18,r19
    movw r30,r0
    clr r1
    add r30,r16
    adc r31,r1
    subi r30,lo8(-(background_map))
    sbci r31,hi8(-(background_map))
    lpm r15,Z
    ldi r19,128
    mul r15,r19
    movw r30,r0
    clr r1
    mov r18,r17
    andi r18,15
    lsl r18
    lsl r18
    lsl r18
    add r30,r18
    adc r31,r1
    subi r30,lo8(-(background_pixels))
    sbci r31,hi8(-(background_pixels))
.set stream_byte,0
.rept 8
    lpm r18,Z+
    sts work+stream_byte,r18
.set stream_byte,stream_byte+1
.endr
    mov r24,r12
    mov r25,r17
    ldi r22,8
    clr r23
    call write_stage_row.constprop.6
    mov r18,r12
    cpi r18,64
    brsh .Lstream_back
    mov r24,r12
    subi r24,-192
    mov r25,r17
    ldi r22,8
    clr r23
    call write_stage_row.constprop.6
.Lstream_back:
    mov r24,r12
    mov r25,r17
    subi r25,-128
    ldi r22,8
    clr r23
    call write_stage_row.constprop.6
    mov r18,r12
    cpi r18,64
    brsh .Lstream_written
    mov r24,r12
    subi r24,-192
    mov r25,r17
    subi r25,-128
    ldi r22,8
    clr r23
    call write_stage_row.constprop.6
.Lstream_written:
    lds r24,jungle_stream_rows
    lds r25,jungle_stream_rows+1
    adiw r24,1
    sts jungle_stream_rows,r24
    sts jungle_stream_rows+1,r25
    inc r17
    sts jungle_stream_row,r17
    mov r18,r17
    andi r18,15
    brne .Lstream_end_row
    mov r18,r17
    dec r18
    swap r18
    andi r18,15
    ldi r19,24
    mul r18,r19
    movw r30,r0
    clr r1
    add r30,r14
    adc r31,r1
    subi r30,lo8(-(background_cache))
    sbci r31,hi8(-(background_cache))
    st Z,r15
.Lstream_end_row:
    cpi r17,112
    brne .Lstream_return
    ldi r30,lo8(window_columns)
    ldi r31,hi8(window_columns)
    add r30,r14
    adc r31,r1
    st Z,r16
    inc r16
    sts jungle_stream_column,r16
    sts jungle_stream_row,r1
    inc r14
    ldi r18,24
    cp r14,r18
    brlo .Lstream_slot_kept
    clr r14
.Lstream_slot_kept:
    sts jungle_stream_slot,r14
    lds r18,jungle_stream_jobs
    inc r18
    sts jungle_stream_jobs,r18
.Lstream_return:
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    ret
.size stream_spare,.-stream_spare
