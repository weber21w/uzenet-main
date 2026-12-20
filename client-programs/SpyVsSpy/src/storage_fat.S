/* Resident read-only FAT16/FAT32, root 8.3 files, 512-byte sectors.
 * Follows FAT chains for directories and file reads; no contiguous-file or
 * bootloader handoff assumptions. Workspace is caller-configured phase RAM.
 * All public functions return 0 success, 1 I/O, 2 bad/unsupported volume,
 * 3 not found, 4 invalid/truncated chain, 5 end of chain. No SD writes.
 * r2-r17/Y preserved; r18-r27/Z and flags clobbered, r1 remains zero.
 */
#include "storage_fat.h"
#define CTX SPY_SD_CONTEXT
#define BUF SPY_SD_BUFFER
.macro L32 addr,a,b,c,d
    lds \a,\addr
    lds \b,\addr+1
    lds \c,\addr+2
    lds \d,\addr+3
.endm
.macro S32 addr,a,b,c,d
    sts \addr,\a
    sts \addr+1,\b
    sts \addr+2,\c
    sts \addr+3,\d
.endm
.macro Z32 a,b,c,d
    clr \a
    clr \b
    clr \c
    clr \d
.endm
.macro INC32 a,b,c,d
    subi \a,255
    sbci \b,255
    sbci \c,255
    sbci \d,255
.endm
.macro DEC32 a,b,c,d
    subi \a,1
    sbci \b,0
    sbci \c,0
    sbci \d,0
.endm
.macro JNE target
    breq .Lskip\@
    rjmp \target
.Lskip\@:
.endm
.macro JEQ target
    brne .Lskip\@
    rjmp \target
.Lskip\@:
.endm
.macro JCS target
    brcc .Lskip\@
    rjmp \target
.Lskip\@:
.endm
.macro JCC target
    brcs .Lskip\@
    rjmp \target
.Lskip\@:
.endm
.macro ENTER
    push r16
    push r17
    push r28
    push r29
.endm
.macro LEAVE
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.endm

.section .progmem.spy_storage,"a",@progbits
spy_self_filename: .ascii "SPYVSSPYUZE"

.section .text.spy_fat_read_lba,"ax",@progbits
/* Input r23:r20 LBA -> fixed sector buffer. */
spy_fat_read_lba:
    ldi r24,lo8(BUF)
    ldi r25,hi8(BUF)
    jmp spy_sd_read_sector

.section .text.spy_fat_mount,"ax",@progbits
.global spy_fat_mount
spy_fat_mount:
    ENTER
    sts CTX+F_KIND,r1
    Z32 r20,r21,r22,r23
    S32 CTX+F_VOLUME,r20,r21,r22,r23
    call spy_fat_read_lba
    tst r24
    JNE .Lmount_return
    call .Lboot_signature
    tst r24
    JNE .Lmount_bad
    lds r18,BUF+11
    lds r19,BUF+12
    tst r18
    brne .Lmount_partition
    cpi r19,2
    breq .Lmount_bpb
.Lmount_partition:
    ldi r28,lo8(BUF+446)
    ldi r29,hi8(BUF+446)
    ldi r16,4
.Lmount_partition_entry:
    ldd r18,Y+4
    cpi r18,4
    breq .Lmount_partition_found
    cpi r18,6
    breq .Lmount_partition_found
    cpi r18,14
    breq .Lmount_partition_found
    cpi r18,11
    breq .Lmount_partition_found
    cpi r18,12
    breq .Lmount_partition_found
    adiw r28,16
    dec r16
    brne .Lmount_partition_entry
    rjmp .Lmount_bad
.Lmount_partition_found:
    ldd r20,Y+8
    ldd r21,Y+9
    ldd r22,Y+10
    ldd r23,Y+11
    S32 CTX+F_VOLUME,r20,r21,r22,r23
    call spy_fat_read_lba
    tst r24
    JNE .Lmount_return
    call .Lboot_signature
    tst r24
    JNE .Lmount_bad
.Lmount_bpb:
    lds r18,BUF+11
    lds r19,BUF+12
    tst r18
    JNE .Lmount_bad
    cpi r19,2
    JNE .Lmount_bad
    lds r18,BUF+13
    tst r18
    JEQ .Lmount_bad
    mov r19,r18
    dec r19
    and r19,r18
    JNE .Lmount_bad
    sts CTX+F_SPC,r18
    clr r19
.Lmount_shift:
    lsr r18
    breq .Lmount_shift_done
    inc r19
    rjmp .Lmount_shift
.Lmount_shift_done:
    sts CTX+F_SHIFT,r19
    lds r20,BUF+14
    lds r21,BUF+15
    clr r22
    clr r23
    mov r18,r20
    or r18,r21
    JEQ .Lmount_bad
    L32 CTX+F_VOLUME,r24,r25,r26,r27
    add r20,r24
    adc r21,r25
    adc r22,r26
    adc r23,r27
    JCS .Lmount_bad
    S32 CTX+F_FAT,r20,r21,r22,r23
    lds r16,BUF+16
    tst r16
    JEQ .Lmount_bad
    sts CTX+F_FATS,r16
    lds r20,BUF+17
    lds r21,BUF+18
    clr r22
    subi r20,lo8(-15)
    sbci r21,hi8(-15)
    sbci r22,255
    lsr r22
    ror r21
    ror r20
    lsr r22
    ror r21
    ror r20
    lsr r22
    ror r21
    ror r20
    lsr r22
    ror r21
    ror r20
    sts CTX+F_ROOT_SECTORS,r20
    sts CTX+F_ROOT_SECTORS+1,r21
    lds r20,BUF+19
    lds r21,BUF+20
    clr r22
    clr r23
    mov r18,r20
    or r18,r21
    brne .Lmount_total_ready
    L32 BUF+32,r20,r21,r22,r23
.Lmount_total_ready:
    S32 CTX+F_TOTAL,r20,r21,r22,r23
    lds r20,BUF+22
    lds r21,BUF+23
    clr r22
    clr r23
    mov r18,r20
    or r18,r21
    brne .Lmount_fat16_layout
    L32 BUF+36,r20,r21,r22,r23
    ldi r18,32
    sts CTX+F_KIND,r18
    L32 BUF+44,r24,r25,r26,r27
    andi r27,15
    S32 CTX+F_ROOT,r24,r25,r26,r27
    lds r18,BUF+42
    lds r19,BUF+43
    or r18,r19
    JNE .Lmount_bad           /* FAT32 filesystem version must be zero */
    lds r18,BUF+17
    lds r19,BUF+18
    or r18,r19
    JNE .Lmount_bad
    rjmp .Lmount_fat_size_ready
.Lmount_fat16_layout:
    ldi r18,16
    sts CTX+F_KIND,r18
.Lmount_fat_size_ready:
    mov r18,r20
    or r18,r21
    or r18,r22
    or r18,r23
    JEQ .Lmount_bad
    S32 CTX+F_FAT_SIZE,r20,r21,r22,r23
    L32 CTX+F_FAT,r24,r25,r26,r27
    lds r16,CTX+F_FATS
.Lmount_add_fats:
    add r24,r20
    adc r25,r21
    adc r26,r22
    adc r27,r23
    JCS .Lmount_bad
    dec r16
    brne .Lmount_add_fats
    lds r18,CTX+F_KIND
    cpi r18,16
    brne .Lmount_root_location_ready
    S32 CTX+F_ROOT,r24,r25,r26,r27
.Lmount_root_location_ready:
    lds r18,CTX+F_ROOT_SECTORS
    lds r19,CTX+F_ROOT_SECTORS+1
    add r24,r18
    adc r25,r19
    adc r26,r1
    adc r27,r1
    JCS .Lmount_bad
    S32 CTX+F_DATA,r24,r25,r26,r27
    /* Cluster count = (volume+total-data start) >> sectors-per-cluster log2. */
    L32 CTX+F_TOTAL,r20,r21,r22,r23
    L32 CTX+F_VOLUME,r18,r19,r30,r31
    add r20,r18
    adc r21,r19
    adc r22,r30
    adc r23,r31
    JCS .Lmount_bad
    sub r20,r24
    sbc r21,r25
    sbc r22,r26
    sbc r23,r27
    JCS .Lmount_bad
    lds r18,CTX+F_SHIFT
    tst r18
    breq .Lmount_cluster_count_ready
.Lmount_cluster_divide:
    lsr r23
    ror r22
    ror r21
    ror r20
    dec r18
    brne .Lmount_cluster_divide
.Lmount_cluster_count_ready:
    S32 CTX+F_CLUSTER_COUNT,r20,r21,r22,r23
    /* The FAT must address every data cluster plus reserved entries 0/1.
     * ceil((count+2) / entries-per-sector), computed without overflow. */
    INC32 r20,r21,r22,r23
    INC32 r20,r21,r22,r23
    lds r18,CTX+F_KIND
    cpi r18,32
    breq .Lmount_capacity32
    ldi r18,255
    ldi r19,8
    rjmp .Lmount_capacity_add
.Lmount_capacity32:
    ldi r18,127
    ldi r19,7
.Lmount_capacity_add:
    add r20,r18
    adc r21,r1
    adc r22,r1
    adc r23,r1
    JCS .Lmount_bad
.Lmount_capacity_shift:
    lsr r23
    ror r22
    ror r21
    ror r20
    dec r19
    brne .Lmount_capacity_shift
    L32 CTX+F_FAT_SIZE,r24,r25,r26,r27
    cp r24,r20
    cpc r25,r21
    cpc r26,r22
    cpc r27,r23
    JCS .Lmount_bad
    L32 CTX+F_CLUSTER_COUNT,r20,r21,r22,r23
    lds r18,CTX+F_KIND
    cpi r18,32
    breq .Lmount_validate_fat32
    mov r18,r22
    or r18,r23
    JNE .Lmount_bad
    ldi r18,lo8(4085)
    cp r20,r18
    ldi r18,hi8(4085)
    cpc r21,r18
    JCS .Lmount_bad
    ldi r18,lo8(65525)
    cp r20,r18
    ldi r18,hi8(65525)
    cpc r21,r18
    JCC .Lmount_bad
    lds r18,CTX+F_ROOT_SECTORS
    lds r19,CTX+F_ROOT_SECTORS+1
    or r18,r19
    JEQ .Lmount_bad
    rjmp .Lmount_valid
.Lmount_validate_fat32:
    ldi r18,lo8(65525)
    cp r20,r18
    ldi r18,hi8(65525)
    cpc r21,r18
    cpc r22,r1
    cpc r23,r1
    JCS .Lmount_bad
    cpi r23,16
    JCC .Lmount_bad
    /* Honor a selected non-mirrored FAT. */
    lds r18,BUF+40
    sbrs r18,7
    rjmp .Lmount_valid
    andi r18,15
    lds r19,CTX+F_FATS
    cp r18,r19
    JCC .Lmount_bad
    tst r18
    breq .Lmount_valid
    L32 CTX+F_FAT,r20,r21,r22,r23
    L32 CTX+F_FAT_SIZE,r24,r25,r26,r27
.Lmount_active_fat:
    add r20,r24
    adc r21,r25
    adc r22,r26
    adc r23,r27
    dec r18
    brne .Lmount_active_fat
    S32 CTX+F_FAT,r20,r21,r22,r23
.Lmount_valid:
    clr r24
    rjmp .Lmount_return
.Lmount_bad:
    sts CTX+F_KIND,r1
    ldi r24,2
.Lmount_return:
    LEAVE
.Lboot_signature:
    lds r18,BUF+510
    cpi r18,0x55
    brne .Lsignature_bad
    lds r18,BUF+511
    cpi r18,0xaa
    brne .Lsignature_bad
    clr r24
    ret
.Lsignature_bad:
    ldi r24,1
    ret

/* Cluster r23:r20 -> first LBA r23:r20; status r24. */
.section .text.spy_fat_cluster_lba,"ax",@progbits
spy_fat_cluster_lba:
    /* Reserved/bad cluster markers are never usable cluster numbers. */
    lds r18,CTX+F_KIND
    cpi r18,16
    brne .Lcluster_reserved32
    mov r18,r22
    or r18,r23
    brne .Lcluster_bad
    cpi r21,255
    brne .Lcluster_subtract
    cpi r20,240
    brsh .Lcluster_bad
    rjmp .Lcluster_subtract
.Lcluster_reserved32:
    cpi r23,15
    brlo .Lcluster_subtract
    brne .Lcluster_bad
    cpi r22,255
    brne .Lcluster_subtract
    cpi r21,255
    brne .Lcluster_subtract
    cpi r20,240
    brsh .Lcluster_bad
.Lcluster_subtract:
    subi r20,2
    sbci r21,0
    sbci r22,0
    sbci r23,0
    brcs .Lcluster_bad
    L32 CTX+F_CLUSTER_COUNT,r24,r25,r26,r27
    cp r20,r24
    cpc r21,r25
    cpc r22,r26
    cpc r23,r27
    brsh .Lcluster_bad
    lds r18,CTX+F_SHIFT
    tst r18
    breq .Lcluster_add
.Lcluster_multiply:
    lsl r20
    rol r21
    rol r22
    rol r23
    brcs .Lcluster_bad
    dec r18
    brne .Lcluster_multiply
.Lcluster_add:
    L32 CTX+F_DATA,r24,r25,r26,r27
    add r20,r24
    adc r21,r25
    adc r22,r26
    adc r23,r27
    brcs .Lcluster_bad
    clr r24
    ret
.Lcluster_bad:
    ldi r24,4
    ret

/* Current cluster -> next r23:r20. Consumes a bounded chain-hop budget.
 * Sector-buffer contents are replaced with the corresponding FAT sector. */
.section .text.spy_fat_next_cluster,"ax",@progbits
spy_fat_next_cluster:
    ENTER
    L32 CTX+F_BUDGET,r24,r25,r26,r27
    mov r18,r24
    or r18,r25
    or r18,r26
    or r18,r27
    JEQ .Lnext_bad
    DEC32 r24,r25,r26,r27
    S32 CTX+F_BUDGET,r24,r25,r26,r27
    mov r16,r20
    clr r17
    lds r18,CTX+F_KIND
    cpi r18,16
    breq .Lnext_fat16
    andi r16,127
    lsl r16
    rol r17
    lsl r16
    rol r17
    ldi r18,7
    rjmp .Lnext_divide
.Lnext_fat16:
    lsl r16
    rol r17
    ldi r18,8
.Lnext_divide:
    lsr r23
    ror r22
    ror r21
    ror r20
    dec r18
    brne .Lnext_divide
    L32 CTX+F_FAT,r24,r25,r26,r27
    add r20,r24
    adc r21,r25
    adc r22,r26
    adc r23,r27
    JCS .Lnext_bad
    call spy_fat_read_lba
    tst r24
    JNE .Lnext_return
    ldi r28,lo8(BUF)
    ldi r29,hi8(BUF)
    add r28,r16
    adc r29,r17
    ld r20,Y+
    ld r21,Y+
    clr r22
    clr r23
    lds r18,CTX+F_KIND
    cpi r18,16
    brne .Lnext_load_fat32
    cpi r21,255
    brne .Lnext_validate
    cpi r20,248
    JCC .Lnext_end
    rjmp .Lnext_validate
.Lnext_load_fat32:
    ld r22,Y+
    ld r23,Y
    andi r23,15
    cpi r23,15
    brne .Lnext_validate
    cpi r22,255
    brne .Lnext_validate
    cpi r21,255
    brne .Lnext_validate
    cpi r20,248
    JCC .Lnext_end
.Lnext_validate:
    /* Validate without losing the returned cluster. */
    S32 CTX+F_TEMP,r20,r21,r22,r23
    call spy_fat_cluster_lba
    tst r24
    JNE .Lnext_reload
    /* Brent cycle detection: constant RAM, one FAT read per cluster hop. */
    L32 CTX+F_TEMP,r20,r21,r22,r23
    L32 CTX+F_ANCHOR,r24,r25,r26,r27
    cp r20,r24
    cpc r21,r25
    cpc r22,r26
    cpc r23,r27
    JEQ .Lnext_bad
    L32 CTX+F_DISTANCE,r24,r25,r26,r27
    INC32 r24,r25,r26,r27
    S32 CTX+F_DISTANCE,r24,r25,r26,r27
    L32 CTX+F_POWER,r18,r19,r30,r31
    cp r24,r18
    cpc r25,r19
    cpc r26,r30
    cpc r27,r31
    brne .Lnext_cycle_ok
    S32 CTX+F_ANCHOR,r20,r21,r22,r23
    sts CTX+F_DISTANCE,r1
    sts CTX+F_DISTANCE+1,r1
    sts CTX+F_DISTANCE+2,r1
    sts CTX+F_DISTANCE+3,r1
    lsl r18
    rol r19
    rol r30
    rol r31
    S32 CTX+F_POWER,r18,r19,r30,r31
.Lnext_cycle_ok:
    clr r24
.Lnext_reload:
    L32 CTX+F_TEMP,r20,r21,r22,r23
    rjmp .Lnext_return
.Lnext_end:
    ldi r24,5
    rjmp .Lnext_return
.Lnext_bad:
    ldi r24,4
.Lnext_return:
    LEAVE

/* Start a new directory/file chain using F_CURRENT. */
.section .text.spy_fat_reset_chain,"ax",@progbits
spy_fat_reset_chain:
    L32 CTX+F_CLUSTER_COUNT,r20,r21,r22,r23
    S32 CTX+F_BUDGET,r20,r21,r22,r23
    L32 CTX+F_CURRENT,r20,r21,r22,r23
    S32 CTX+F_ANCHOR,r20,r21,r22,r23
    ldi r18,1
    sts CTX+F_POWER,r18
    sts CTX+F_POWER+1,r1
    sts CTX+F_POWER+2,r1
    sts CTX+F_POWER+3,r1
    sts CTX+F_DISTANCE,r1
    sts CTX+F_DISTANCE+1,r1
    sts CTX+F_DISTANCE+2,r1
    sts CTX+F_DISTANCE+3,r1
    ret

.section .text.spy_fat_open_self,"ax",@progbits
.global spy_fat_open_self
spy_fat_open_self:
    ldi r24,lo8(spy_self_filename)
    ldi r25,hi8(spy_self_filename)
    jmp spy_fat_open

/* r25:r24 flash pointer to eleven-byte 8.3 name (no dot). */
.section .text.spy_fat_open,"ax",@progbits
.global spy_fat_open
spy_fat_open:
    ENTER
    movw r30,r24
    ldi r26,lo8(CTX+F_NAME)
    ldi r27,hi8(CTX+F_NAME)
    ldi r18,11
.Lopen_name:
    lpm r19,Z+
    st X+,r19
    dec r18
    brne .Lopen_name
    L32 CTX+F_CLUSTER_COUNT,r20,r21,r22,r23
    S32 CTX+F_BUDGET,r20,r21,r22,r23
    L32 CTX+F_ROOT,r20,r21,r22,r23
    lds r18,CTX+F_KIND
    cpi r18,16
    brne .Lopen_fat32
    lds r18,CTX+F_ROOT_SECTORS
    lds r19,CTX+F_ROOT_SECTORS+1
    sts CTX+F_DIR_REMAIN,r18
    sts CTX+F_DIR_REMAIN+1,r19
    rjmp .Lopen_dir_lba
.Lopen_fat32:
    cpi r18,32
    JNE .Lopen_bad
    S32 CTX+F_CURRENT,r20,r21,r22,r23
    call spy_fat_reset_chain
    call spy_fat_cluster_lba
    tst r24
    JNE .Lopen_return
    sts CTX+F_CLUSTER_SECTOR,r1
.Lopen_dir_lba:
    S32 CTX+F_SECTOR,r20,r21,r22,r23
.Lopen_sector:
    L32 CTX+F_SECTOR,r20,r21,r22,r23
    call spy_fat_read_lba
    tst r24
    JNE .Lopen_return
    ldi r28,lo8(BUF)
    ldi r29,hi8(BUF)
    ldi r16,16
.Lopen_entry:
    ld r18,Y
    tst r18
    JEQ .Lopen_not_found
    cpi r18,0xe5
    JEQ .Lopen_entry_next
    ldd r18,Y+11
    andi r18,0x18               /* LFN has volume bit too */
    JNE .Lopen_entry_next
    movw r30,r28
    ldi r26,lo8(CTX+F_NAME)
    ldi r27,hi8(CTX+F_NAME)
    ldi r17,11
.Lopen_compare:
    ld r18,Z+
    ld r19,X+
    cp r18,r19
    JNE .Lopen_entry_next
    dec r17
    brne .Lopen_compare
    ldd r20,Y+26
    ldd r21,Y+27
    clr r22
    clr r23
    lds r18,CTX+F_KIND
    cpi r18,16
    breq .Lopen_cluster_loaded
    ldd r22,Y+20
    ldd r23,Y+21
    andi r23,15
.Lopen_cluster_loaded:
    S32 CTX+F_FIRST,r20,r21,r22,r23
    S32 CTX+F_CURRENT,r20,r21,r22,r23
    ldd r24,Y+28
    ldd r25,Y+29
    ldd r26,Y+30
    ldd r27,Y+31
    S32 CTX+F_SIZE,r24,r25,r26,r27
    call spy_fat_cluster_lba
    tst r24
    JNE .Lopen_return
    S32 CTX+F_SECTOR,r20,r21,r22,r23
    sts CTX+F_CLUSTER_SECTOR,r1
    call spy_fat_reset_chain
    clr r24
    rjmp .Lopen_return
.Lopen_entry_next:
    adiw r28,32
    dec r16
    breq .Lopen_sector_done
    rjmp .Lopen_entry
.Lopen_sector_done:
    lds r18,CTX+F_KIND
    cpi r18,16
    brne .Lopen_dir_next32
    lds r24,CTX+F_DIR_REMAIN
    lds r25,CTX+F_DIR_REMAIN+1
    sbiw r24,1
    JEQ .Lopen_not_found
    sts CTX+F_DIR_REMAIN,r24
    sts CTX+F_DIR_REMAIN+1,r25
    rjmp .Lopen_dir_increment
.Lopen_dir_next32:
    call spy_fat_advance
    tst r24
    JEQ .Lopen_sector
    cpi r24,5
    breq .Lopen_not_found
    rjmp .Lopen_return
.Lopen_dir_increment:
    L32 CTX+F_SECTOR,r20,r21,r22,r23
    INC32 r20,r21,r22,r23
    S32 CTX+F_SECTOR,r20,r21,r22,r23
    rjmp .Lopen_sector
.Lopen_bad:
    ldi r24,2
    rjmp .Lopen_return
.Lopen_not_found:
    ldi r24,3
.Lopen_return:
    LEAVE

/* Advance current file/directory by one sector, following fragmentation.
 * This may replace the sector buffer with a FAT sector at cluster edges. */
.section .text.spy_fat_advance,"ax",@progbits
.global spy_fat_advance
spy_fat_advance:
    lds r18,CTX+F_CLUSTER_SECTOR
    inc r18
    lds r19,CTX+F_SPC
    cp r18,r19
    brsh .Ladvance_cluster
    sts CTX+F_CLUSTER_SECTOR,r18
    L32 CTX+F_SECTOR,r20,r21,r22,r23
    INC32 r20,r21,r22,r23
    S32 CTX+F_SECTOR,r20,r21,r22,r23
    clr r24
    ret
.Ladvance_cluster:
    L32 CTX+F_CURRENT,r20,r21,r22,r23
    call spy_fat_next_cluster
    tst r24
    brne .Ladvance_return
    S32 CTX+F_CURRENT,r20,r21,r22,r23
    call spy_fat_cluster_lba
    tst r24
    brne .Ladvance_return
    S32 CTX+F_SECTOR,r20,r21,r22,r23
    sts CTX+F_CLUSTER_SECTOR,r1
.Ladvance_return:
    ret

.section .text.spy_fat_read_current,"ax",@progbits
.global spy_fat_read_current
spy_fat_read_current:
    L32 CTX+F_SECTOR,r20,r21,r22,r23
    jmp spy_fat_read_lba
