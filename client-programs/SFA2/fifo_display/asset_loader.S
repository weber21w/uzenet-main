/* GPL-3.0-or-later. Hand-written startup and bulk asset loader.
 * All operations use the normal AVR ABI and remain interruptible. */
#include <avr/io.h>
#include "loader_runtime.inc"
#include "loader_macros.inc"
.section .text.CopyDiskBank,"ax",@progbits
.global CopyDiskBank
.type CopyDiskBank,@function
/* source=r22..25, SPI destination=r18..21, bytes=r14..17.
 * Destination high byte is unobservable: the SPI API accepts bank8/address16.
 * load_fraction is foreground-only; commit it once per completed chunk. */
CopyDiskBank:
    lds r26,walk_load_bytes
    lds r27,walk_load_bytes+1
    lds r30,walk_load_bytes+2
    lds r31,walk_load_bytes+3
    ADD32 r26,r27,r30,r31,r14,r15,r16,r17
    sts walk_load_bytes,r26
    sts walk_load_bytes+1,r27
    sts walk_load_bytes+2,r30
    sts walk_load_bytes+3,r31
    lds r0,walk_error
    inc r0
    inc r0
    brne 1f
    clr r24
    ret
1:  push r4
    push r5
    push r6
    push r8
    push r9
    push r10
    push r11
    push r12
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    push r1
    push r1
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    movw r10,r18
    mov r12,r20
    ADDI32 r22,r23,r24,r25,61952
    call pf_lseek
    or r24,r25
    breq .Lcopy_loop
    ldi r24,6
    rjmp .Lcopy_done
.Lcopy_loop:
    TEST32 r14,r15,r16,r17,r24
    brne 1f
    clr r24
    rjmp .Lcopy_done
1:  /* Read through the next physical sector boundary. Each following full
     * sector is fetched once, rather than once per 128-byte SPI write. */
    lds r22,walk_cache+22
    lds r23,walk_cache+23
    andi r23,1
    clr r24
    ldi r25,2
    sub r24,r22
    sbc r25,r23
    mov r18,r16
    or r18,r17
    brne 1f
    cp r14,r24
    cpc r15,r25
    brsh 1f
    movw r24,r14
1:  movw r8,r24
    movw r22,r24
    movw r20,r28
    subi r20,255
    sbci r21,255
    ldi r24,lo8(bounds+1024)
    ldi r25,hi8(bounds+1024)
    call pf_read
    or r24,r25
    brne .Lcopy_read_error
    ldd r24,Y+1
    ldd r25,Y+2
    cp r24,r8
    cpc r25,r9
    breq 1f
.Lcopy_read_error:
    ldi r24,5
    rjmp .Lcopy_done
1:  ldi r24,lo8(bounds+1024)
    ldi r25,hi8(bounds+1024)
    movw r4,r24
.Lcopy_write:
    ldi r18,128
    tst r9
    brne 1f
    cp r8,r18
    brsh 1f
    mov r18,r8
1:  mov r6,r18
    mov r24,r12
    movw r22,r10
    movw r20,r4
    clr r19
    call SpiRamWriteFrom
    add r10,r6
    adc r11,r1
    adc r12,r1
    add r4,r6
    adc r5,r1
    sub r14,r6
    sbc r15,r1
    sbc r16,r1
    sbc r17,r1
    sub r8,r6
    sbc r9,r1
    mov r24,r6
    call CopyProgress
    mov r24,r8
    or r24,r9
    brne .Lcopy_write
    rjmp .Lcopy_loop
.Lcopy_done:
    pop r0
    pop r0
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop r6
    pop r5
    pop r4
    ret
.size CopyDiskBank,.-CopyDiskBank

.section .text.CopyProgress,"ax",@progbits
.global CopyProgress
.type CopyProgress,@function
CopyProgress:
    mov r18,r24
    lds r24,load_fraction
    lds r25,load_fraction+1
    add r24,r18
    adc r25,r1
    lds r22,load_step
    lds r23,load_step+1
    lds r18,load_pixel
.Lcopy_progress:
    cp r24,r22
    cpc r25,r23
    brlo .Lcopy_progress_done
    cpi r18,160
    brsh .Lcopy_progress_done
    sub r24,r22
    sbc r25,r23
    mov r26,r18
    lsr r26
    lsr r26
    lsr r26
    clr r27
    subi r26,lo8(-(bounds))
    sbci r27,hi8(-(bounds))
    mov r21,r18
    andi r21,7
    ldi r20,128
    tst r21
    breq 2f
1:  lsr r20
    dec r21
    brne 1b
2:  ld r0,X
    or r0,r20
    st X,r0
    inc r18
    sts load_pixel,r18
    rjmp .Lcopy_progress
.Lcopy_progress_done:
    sts load_fraction,r24
    sts load_fraction+1,r25
    ret
.size CopyProgress,.-CopyProgress

.section .text.BootCopy,"ax",@progbits
.global BootCopy
.type BootCopy,@function
/* first/last=r24/r22; hidden=r18..21. Twelve-byte metadata on stack. */
BootCopy:
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    mov r8,r24
    mov r9,r22
    movw r10,r18
    movw r12,r20
    ldi r18,12
1:  push r1
    dec r18
    brne 1b
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
.Lboot_loop:
    cp r8,r9
    brlo 1f
    clr r24
    rjmp .Lboot_done
1:  ldi r24,12
    mul r8,r24
    call FrontendShared7
    ADDI32 r22,r23,r24,r25,L_BOOT_PLAN_SLOT
    call FrontendShared1
    LD32 r22,r23,r24,r25,Y,9
    cp r10,r22
    cpc r11,r23
    cpc r12,r24
    cpc r13,r25
    brlo .Lboot_copy
    SUB32 r10,r11,r12,r13,r22,r23,r24,r25
    rjmp .Lboot_next
.Lboot_copy:
    SUB32 r22,r23,r24,r25,r10,r11,r12,r13
    ST32 r22,r23,r24,r25,Y,9
    LD32 r22,r23,r24,r25,Y,1
    ADD32 r22,r23,r24,r25,r10,r11,r12,r13
    LD32 r18,r19,r20,r21,Y,5
    ADD32 r18,r19,r20,r21,r10,r11,r12,r13
    LD32 r14,r15,r16,r17,Y,9
    call CopyDiskBank
    tst r24
    brne .Lboot_done
    ZERO32 r10,r11,r12,r13
.Lboot_next:
    inc r8
    rjmp .Lboot_loop
.Lboot_done:
    ldi r18,12
1:  pop r0
    dec r18
    brne 1b
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    ret
.size BootCopy,.-BootCopy

/* Constants are full32-bit source offsets and physical SPI destinations. */
.macro COPY source,dest,count
    LI32 r22,r23,r24,r25,\source
    LI32 r18,r19,r20,r21,\dest
    /* Byte-count args use two low callee-save registers; load through r0. */
    ldi r16,lo8(\count)
    mov r14,r16
    ldi r16,hi8(\count)
    mov r15,r16
    ldi r16,hh8(\count)
    ldi r17,hhi8(\count)
    call CopyDiskBank
.endm
.section .text.Load,"ax",@progbits
.global Load
.type Load,@function
Load:
    push r14
    push r15
    push r16
    push r17
    call SdCacheBegin
    SPEED 1
    lds r24,walk_load_count
    lds r25,walk_load_count+1
    adiw r24,1
    sts walk_load_count+1,r25
    sts walk_load_count,r24
    ldi r24,lo8(walk_cache)
    ldi r25,hi8(walk_cache)
    call pf_mount
    or r24,r25
    ldi r24,1
    breq 1f
    rjmp .Lload_return
1:  call SpiRamInitGetSize
    sts walk_spi_banks,r24
    cpi r24,64
    ldi r24,2
    brsh 1f
    rjmp .Lload_return
1:  call ArchiveOpen
    tst r24
    breq 1f
    rjmp .Lload_return
1:  COPY L_ARCHIVE_AUDIO_DIRECTORY,L_AUDIO_DIRECTORY_SLOT,L_AUDIO_DIRECTORY_BYTES
    tst r24
    brne .Lload_copied
    COPY L_SPARK_DISK,L_SPARK_SLOT,L_SPARK_BYTES
    tst r24
    brne .Lload_copied
    clr r24
#ifdef L_BOOT_MENU_INITIAL_PLAN_END
    ldi r22,L_BOOT_MENU_INITIAL_PLAN_END
#else
    ldi r22,5
#endif
    ZERO32 r18,r19,r20,r21
    call BootCopy
.Lload_copied:
    mov r17,r24
    call SdCacheEnd
    SPEED 0
    tst r17
    brne .Lload_clear
    lds r18,game_campaign
    tst r18
    breq .Lload_clear
    call IntroPlay
    mov r17,r24
    lds r18,bounds+520
    lds r19,bounds+521
    lds r20,bounds+522
    lds r21,bounds+523
    call FrontendShared8
    tst r17
    breq .Lload_clear
    call AudioStop
    sts walk_ready,r1
    rjmp .Lload_result
.Lload_clear:
    call FrontendShared0
    tst r17
    brne .Lload_result
    ldi r18,2
    sts loaded_menu,r18
.Lload_result:
    mov r24,r17
.Lload_return:
    call SdCacheEnd
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.size Load,.-Load

.section .text.LoadingBar,"ax",@progbits
.global LoadingBar
.type LoadingBar,@function
LoadingBar:
    /* libgcc's hand-written divider: dividend r22..25, divisor/quotient
     * r18..21. Only low16 quotient bits survive the original assignment. */
    ldi r18,160
    clr r19
    clr r20
    clr r21
    call __udivmodsi4
    subi r18,255
    sbci r19,255
    sts load_step+1,r19
    sts load_step,r18
    sts load_fraction,r1
    sts load_fraction+1,r1
    sts load_pixel,r1
    call FrontendShared0
    ldi r26,lo8(bounds)
    ldi r27,hi8(bounds)
    ldi r18,20
1:  st X+,r1
    dec r18
    brne 1b
    ldi r18,255
    sts walk_error,r18
    ldi r24,(L_FIRST_RENDER_LINE+L_SFA2_VISIBLE_HEIGHT/2)
    ldi r22,1
    jmp SetRenderingParameters
.size LoadingBar,.-LoadingBar

.section .text.SceneKey,"ax",@progbits
.global SceneKey
.type SceneKey,@function
SceneKey:
    lds r18,game+27
    tst r18
    breq 1f
    lds r24,game_player
    clr r25
    subi r24,lo8(-324)
    sbci r25,hi8(-324)
    ret
1:  ldi r24,1
    call FighterIdentity
    mov r20,r24
    lds r24,game_player
    ldi r18,L_FIGHTER_COUNT
    mul r24,r18
    movw r24,r0
    clr r1
    add r24,r20
    adc r25,r1
    ret
.size SceneKey,.-SceneKey

.section .text.ArchiveOpen,"ax",@progbits
.type ArchiveOpen,@function
ArchiveOpen:
    clr r24
    clr r25
    call pf_open
    or r24,r25
    ldi r24,3
    breq 1f
    ret
1:  lds r22,walk_cache+26
    lds r23,walk_cache+27
    lds r24,walk_cache+28
    lds r25,walk_cache+29
    ADDI32 r22,r23,r24,r25,-(61952+L_ARCHIVE_BYTES)
    TEST32 r22,r23,r24,r25,r18
    ldi r24,4
    brne 1f
    clr r24
1:  ret
.size ArchiveOpen,.-ArchiveOpen

.section .text.LoadFighterBanks,"ax",@progbits
.global LoadFighterBanks
.type LoadFighterBanks,@function
LoadFighterBanks:
    ldi r24,lo8(walk_cache)
    ldi r25,hi8(walk_cache)
    call pf_mount
    or r24,r25
    ldi r24,1
    breq 1f
    ret
1:  call ArchiveOpen
    tst r24
    breq 1f
    ret
1:  ldi r24,4
    ldi r22,L_BOOT_PLAN_COUNT
#ifdef L_BOOT_MENU_PLAN_END
    lds r18,game_menu
    dec r18
    cpi r18,2
    brsh 2f
    ldi r22,L_BOOT_MENU_PLAN_END
2:
#endif
    lds r18,boot_loaded
    lds r19,boot_loaded+1
    lds r20,boot_loaded+2
    lds r21,boot_loaded+3
    call BootCopy
    tst r24
    breq 1f
    ret
1:  lds r18,walk_error
    cpi r18,254
    breq 1f
    LI32 r18,r19,r20,r21,L_BOOT_RESIDENT_BYTES
#ifdef L_BOOT_MENU_RESIDENT_BYTES
    lds r24,game_menu
    dec r24
    cpi r24,2
    brsh 2f
    LI32 r18,r19,r20,r21,L_BOOT_MENU_RESIDENT_BYTES
2:  lds r22,boot_loaded
    lds r23,boot_loaded+1
    lds r24,boot_loaded+2
    lds r25,boot_loaded+3
    cp r22,r18
    cpc r23,r19
    cpc r24,r20
    cpc r25,r21
    brsh 1f
#endif
    call FrontendShared8
1:  lds r18,game_menu
    cpi r18,2
    brne 1f
    LI32 r22,r23,r24,r25,(L_SELECT_DISK_OFFSET+L_FIGHTER_COUNT*25600)
    LI32 r18,r19,r20,r21,(L_SELECT_BG_OFFSET+L_FIGHTER_COUNT*25600)
    rjmp LoadMenuBank
1:  cpi r18,1
    brne 1f
    lds r18,menu_idle_dirty
    tst r18
    breq 2f
    call RestoreMenuIdle
    tst r24
    breq 2f
    ret
2:
    LI32 r22,r23,r24,r25,L_SELECT_DISK_OFFSET
    LI32 r18,r19,r20,r21,L_SELECT_BG_OFFSET
    rjmp LoadMenuBank
1:  cpi r18,3
    brne 1f
    jmp LoadVersusBanks
1:  jmp LoadCombatBanks
.size LoadFighterBanks,.-LoadFighterBanks

.section .text.RestoreMenuIdle,"ax",@progbits
.type RestoreMenuIdle,@function
RestoreMenuIdle:
    push r14
    push r15
    push r16
    push r17
    LI32 r22,r23,r24,r25,L_ARCHIVE_MENU_IDLE
    LI32 r18,r19,r20,r21,L_MENU_IDLE_SLOT
    ldi r30,lo8(L_MENU_IDLE_BYTES)
    mov r14,r30
    ldi r30,hi8(L_MENU_IDLE_BYTES)
    mov r15,r30
    ldi r16,hh8(L_MENU_IDLE_BYTES)
    ldi r17,hhi8(L_MENU_IDLE_BYTES)
    call CopyDiskBank
    tst r24
    brne 1f
#ifdef L_DIALOGUE_RESTORE_MUSIC_DISK
    LI32 r22,r23,r24,r25,L_DIALOGUE_RESTORE_MUSIC_DISK
    LI32 r18,r19,r20,r21,L_DIALOGUE_MUSIC_FIRST_SLOT
    ldi r30,lo8(L_DIALOGUE_RESTORE_MUSIC_BYTES)
    mov r14,r30
    ldi r30,hi8(L_DIALOGUE_RESTORE_MUSIC_BYTES)
    mov r15,r30
    ldi r16,hh8(L_DIALOGUE_RESTORE_MUSIC_BYTES)
    ldi r17,hhi8(L_DIALOGUE_RESTORE_MUSIC_BYTES)
    call CopyDiskBank
    tst r24
    brne 1f
#endif
    lds r18,walk_error
    cpi r18,254
    breq 1f
    sts menu_idle_dirty,r1
1:  pop r17
    pop r16
    pop r15
    pop r14
    ret

.section .text.LoadMenuBank,"ax",@progbits
.type LoadMenuBank,@function
LoadMenuBank:
    push r14
    push r15
    push r16
    push r17
    clr r14
    clr r17
    lds r16,game_menu
    cpi r16,1
    breq 1f
    ldi r16,100
    mov r15,r16
    clr r16
    rjmp 2f
1:  ldi r16,hi8(L_FIGHTER_COUNT*25600)
    mov r15,r16
    ldi r16,hh8(L_FIGHTER_COUNT*25600)
2:
    call CopyDiskBank
    pop r17
    pop r16
    pop r15
    pop r14
    tst r24
    brne 1f
    lds r18,walk_error
    cpi r18,254
    breq 1f
    lds r18,game_menu
    sts loaded_menu,r18
    ldi r18,255
    sts loaded_fighters,r18
1:  ret
.size LoadMenuBank,.-LoadMenuBank

.section .text.LoadVersusBanks,"ax",@progbits
.type LoadVersusBanks,@function
LoadVersusBanks:
    call SceneKey
    lds r18,loaded_menu
    lds r19,game_menu
    cp r18,r19
    brne .Lversus_begin
    lds r18,loaded_versus
    lds r19,loaded_versus+1
    cp r18,r24
    cpc r19,r25
    brne .Lversus_begin
    clr r24
    ret
.Lversus_begin:
    push r8
    push r9
    push r10
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    push r1
    push r1
    movw r8,r24
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    lds r18,game+27
    tst r18
    brne .Lversus_map
    /* pair *25600 == pair *100 <<8, full32 result. */
    mov r19,r25
    ldi r18,100
    mul r24,r18
    clr r22
    mov r23,r0
    mov r24,r1
    clr r25
    mul r19,r18
    add r24,r0
    adc r25,r1
    clr r1
    ADDI32 r22,r23,r24,r25,L_ARCHIVE_VERSUS_BASE
    LI32 r18,r19,r20,r21,L_VS_BG_SLOT
    call FrontendShared9
    breq .Lversus_map
    rjmp .Lversus_done
.Lversus_map:
    lds r18,game+27
    tst r18
    brne 1f
    call LoadCombatBanks
    tst r24
    breq 1f
    rjmp .Lversus_done
1:
    std Y+1,r1
    std Y+2,r1
    lds r18,game_mode
    tst r18
    brne .Lversus_pages
    movw r22,r8
    lsl r22
    rol r23
    clr r24
    clr r25
    ADDI32 r22,r23,r24,r25,L_DIALOGUE_SLOT
    movw r20,r28
    subi r20,255
    sbci r21,255
    ldi r18,2
    clr r19
    call AudioRead
.Lversus_pages:
    ldd r10,Y+2
    tst r10
    breq .Lversus_commit
#ifdef L_DIALOGUE_DIRECTORY_SLOT
    ldd r24,Y+1
    mov r22,r10
    call CopySceneBank
#else
    ldd r18,Y+1
    subi r18,1
    sbc r25,r25
    andi r25,0xf0
    mov r24,r18
    swap r24
    andi r24,0xf0
    swap r18
    andi r18,15
    or r25,r18
    clr r22
    clr r23
    ADDI32 r22,r23,r24,r25,L_DIALOGUE_DISK
    lds r18,game+27
    tst r18
    breq .Lversus_short_pages
    LI32 r18,r19,r20,r21,L_SELECT_BG_OFFSET
    clr r14
    clr r15
    ldi r16,16
    clr r17
    rjmp .Lversus_copy_pages
.Lversus_short_pages:
    LI32 r18,r19,r20,r21,L_MENU_IDLE_SLOT
    /* At most four pre-match pages fit in the temporarily unused idle bank. */
    ldi r30,100
    mul r10,r30
    clr r14
    mov r15,r0
    mov r16,r1
    clr r17
    clr r1
.Lversus_copy_pages:
    call CopyDiskBank
#endif
    tst r24
    breq .Lversus_commit
    rjmp .Lversus_done
.Lversus_commit:
    lds r18,walk_error
    cpi r18,254
    breq .Lversus_ok
    sts loaded_versus,r8
    sts loaded_versus+1,r9
    lds r18,game_menu
    sts loaded_menu,r18
    sts dialogue_pages,r10
    ldi r18,44
    mul r10,r18
    movw r18,r0
    clr r1
    add r19,r10
    lds r24,game_prefight
    lds r25,game_prefight+1
    add r24,r18
    adc r25,r19
    sts game_prefight+1,r25
    sts game_prefight,r24
    tst r10
    breq .Lversus_ok
#ifdef L_DIALOGUE_MUSIC_FIRST_SLOT
    ldi r18,1
    sts menu_idle_dirty,r18
#endif
    lds r18,game+27
    tst r18
    brne 1f
    ldi r18,1
    sts menu_idle_dirty,r18
    rjmp .Lversus_ok
1:
    ldi r18,255
    sts loaded_fighters,r18
    sts loaded_fighters+1,r18
.Lversus_ok:
    clr r24
.Lversus_done:
    pop r0
    pop r0
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r10
    pop r9
    pop r8
    ret
.size LoadVersusBanks,.-LoadVersusBanks

.section .text.LoadCombatBanks,"ax",@progbits
.type LoadCombatBanks,@function
LoadCombatBanks:
    push r8
    push r9
    push r10
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    ldi r18,12
1:  push r1
    dec r18
    brne 1b
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    clr r24
    call FighterIdentity
    mov r9,r24
    ldi r24,1
    call FighterIdentity
    clr r10
    cp r9,r24
    brne 1f
    inc r10
1:  lds r18,walk_error
    cpi r18,254
    breq 1f
    sts loaded_menu,r1
1:  clr r8
.Lcombat_fighter:
    mov r24,r8
    call FighterIdentity
    mov r9,r24
    ldi r26,lo8(loaded_fighters)
    ldi r27,hi8(loaded_fighters)
    add r26,r8
    adc r27,r1
    ld r18,X
    cp r18,r9
    brne .Lcombat_fighter_read
    tst r8
    brne 991f
    rjmp .Lcombat_next
991:
    lds r18,loaded_alternate
    cp r18,r10
    brne 991f
    rjmp .Lcombat_next
991:
.Lcombat_fighter_read:
    mov r22,r9
    clr r23
    lsl r22
    rol r23
    lsl r22
    rol r23
    lsl r22
    rol r23
    lsl r22
    rol r23
    clr r24
    clr r25
    ADDI32 r22,r23,r24,r25,L_FIGHTER_DIRECTORY_SLOT
    call FrontendShared1
    tst r8
    breq 1f
    tst r10
    breq 1f
    LD32 r22,r23,r24,r25,Y,5
    rjmp 2f
1:  LD32 r22,r23,r24,r25,Y,1
2:  LI32 r18,r19,r20,r21,L_WALK_SPRITE_OFFSET
    tst r8
    breq 1f
    ADDI32 r18,r19,r20,r21,L_ALTERNATE_GRAPHICS_DELTA
1:  LD32 r14,r15,r16,r17,Y,9
    call CopyDiskBank
    tst r24
    breq 1f
    rjmp .Lcombat_done
1:  lds r18,walk_error
    cpi r18,254
    brne 991f
    rjmp .Lcombat_next
991:
    ldi r26,lo8(loaded_fighters)
    ldi r27,hi8(loaded_fighters)
    add r26,r8
    adc r27,r1
    st X,r9
    tst r8
    brne 991f
    rjmp .Lcombat_next
991:
    sts loaded_alternate,r10
.Lcombat_next:
    inc r8
    ldi r18,2
    cp r8,r18
    brsh 1f
    rjmp .Lcombat_fighter
1:  ldi r24,1
    call FighterIdentity
    lds r18,loaded_stage
    cp r18,r24
    brne 1f
    rjmp .Lcombat_ok
1:  ldi r18,16
    mul r24,r18
    call FrontendShared7
    ADDI32 r22,r23,r24,r25,(L_FIGHTER_DIRECTORY_SLOT+12)
    movw r20,r28
    subi r20,255
    sbci r21,255
    ldi r18,4
    clr r19
    call AudioRead
    LD32 r22,r23,r24,r25,Y,1
    LI32 r18,r19,r20,r21,L_WALK_BG_OFFSET
    call FrontendShared9
    brne .Lcombat_music
    LD32 r22,r23,r24,r25,Y,1
    ADDI32 r22,r23,r24,r25,25600
    LI32 r18,r19,r20,r21,L_SUPER_BG_OFFSET
    call CopyDiskBank
.Lcombat_music:
    mov r9,r24
    ldi r24,1
    call FighterIdentity
    ldi r18,8
    mul r24,r18
    call FrontendShared7
    ADDI32 r22,r23,r24,r25,L_MUSIC_DIRECTORY_SLOT
    movw r20,r28
    subi r20,255
    sbci r21,255
    ldi r18,8
    clr r19
    call AudioRead
    tst r9
    brne .Lcombat_result
    LD32 r22,r23,r24,r25,Y,1
    LI32 r18,r19,r20,r21,L_MUSIC_SLOT
    LD32 r14,r15,r16,r17,Y,5
    call CopyDiskBank
    tst r24
    brne .Lcombat_done
    lds r18,walk_error
    cpi r18,254
    breq .Lcombat_ok
    ldi r24,1
    call FighterIdentity
    sts loaded_stage,r24
.Lcombat_ok:
    clr r24
    rjmp .Lcombat_done
.Lcombat_result:
    mov r24,r9
.Lcombat_done:
    ldi r18,12
1:  pop r0
    dec r18
    brne 1b
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r10
    pop r9
    pop r8
    ret
.size LoadCombatBanks,.-LoadCombatBanks
