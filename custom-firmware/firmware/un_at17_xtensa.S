/* ============================================================================
 * custom-firmware/firmware/un_at17_xtensa.S
 *
 * Pure Xtensa LX106 (CALL0 ABI) assembly implementation of the AT 1.7
 * _CUR/_DEF compatibility layer (portable C reference in src/un_at17.c).
 *
 * Verified bit-for-bit against src/un_at17.c and tests/test_at17.c in
 * qemu-system-xtensa (tools/check_at17.py) and confirmed on hardware with
 * UzeboxPC (UZECONF / NET.COM).
 *
 * Placement & footprint:
 *   - All code lives in .text.un_at17 (.flash.text / IROM0; 0 bytes IRAM).
 *   - Shared 8-byte state lives in .bss.un_at17_st (4-byte aligned; same as C).
 *   - Single 101-byte rodata block (.rodata.un_at17) holds the command list
 *     and "_CUR_DEF" with zero format strings and only 4 shared literals.
 *
 * Assembler flags (configured in main/CMakeLists.txt):
 *   -Wa,--text-section-literals -Wa,--longcalls
 * ============================================================================ */

#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#endif

#if (defined(CONFIG_UN_ENABLE) && defined(CONFIG_IDF_TARGET_ESP8266)) || defined(UN_AT17_ASM_TEST)

/* ----------------------------------------------------------------------------
 * Shared DRAM BSS state (8 bytes):
 *   +0  un_at17_name   (const char *, NULL when no AT 1.7 command is active)
 *   +4  un_at17_flash  (uint32_t, 0 = _CUR, 1 = _DEF)
 * ---------------------------------------------------------------------------- */
    .section .bss.un_at17_st, "aw", @nobits
    .align 4
    .global un_at17_name
    .type   un_at17_name, @object
un_at17_st:
un_at17_name:
    .space 8
    .size un_at17_name, 4
    .size un_at17_st, 8

/* ----------------------------------------------------------------------------
 * Read-only command list + suffix string (101 bytes total; zero format strings).
 *   +0  "+CWCOUNTRY+CWMODE+...+SYSMSG+\0" (92 bytes; _DEF searches from +10
 *       to reject +CWCOUNTRY_DEF with no extra branch).
 *   +92 "_CUR_DEF\0" (9 bytes; reached via addi +92 with zero extra literal).
 * ---------------------------------------------------------------------------- */
    .section .rodata.un_at17, "a", @progbits
    .align 4
.Lnames:
    .asciz "+CWCOUNTRY+CWMODE+CWJAP+CWSAP+CWDHCP+CWDHCPS+CIPSTAMAC+CIPAPMAC+CIPSTA+CIPAP+CIPDNS+SYSMSG+"
.Lcurdef:
    .asciz "_CUR_DEF"
    .equ CURDEF_OFF, 92

/* ----------------------------------------------------------------------------
 * Single flash code section with 4 shared literals for all 5 wrappers and
 * internal helpers (0 bytes IRAM, shared 48-byte epilogue).
 * ---------------------------------------------------------------------------- */
    .section .text.un_at17, "ax"
    .align 4
    .literal_position
    .literal .Lst,              un_at17_st
    .literal .Lnames_ptr,       .Lnames
    .literal .Lreal_sys_store,  __real_at_sys_store_mode_is_flash
    .literal .Lreal_nvm_sysmsg, __real_at_nvm_sys_msg_set

/* ============================================================================
 * Internal leaf helper: .L_stpcpy(a2 = dst, a3 = src) -> a2 = ptr to NUL
 * Clobbers: a3, a4
 * ============================================================================ */
    .align 4
.L_stpcpy:
    l8ui    a4, a3, 0
    s8i     a4, a2, 0
    beqz.n  a4, 1f
    addi.n  a2, a2, 1
    addi.n  a3, a3, 1
    j       .L_stpcpy
1:  ret.n

/* ============================================================================
 * Internal leaf helper: .L_crlf(a2 = ptr) -> writes "\r\n\0" at a2[0..2]
 * Clobbers: a4
 * ============================================================================ */
    .align 4
.L_crlf:
    movi.n  a4, 13
    s8i     a4, a2, 0
    movi.n  a4, 10
    s8i     a4, a2, 1
    movi.n  a4, 0
    s8i     a4, a2, 2
    ret.n

/* ============================================================================
 * bool __wrap_at_sys_store_mode_is_flash(void)
 *   return un_at17_name ? un_at17_flash : __real_at_sys_store_mode_is_flash();
 * ============================================================================ */
    .align 4
    .global __wrap_at_sys_store_mode_is_flash
    .type   __wrap_at_sys_store_mode_is_flash, @function
__wrap_at_sys_store_mode_is_flash:
    l32r    a3, .Lst
    l32i.n  a2, a3, 0               /* un_at17_name */
    beqz.n  a2, 1f
    l32i.n  a2, a3, 4               /* un_at17_flash */
    ret.n
1:  l32r    a3, .Lreal_sys_store
    jx      a3
    .size __wrap_at_sys_store_mode_is_flash, . - __wrap_at_sys_store_mode_is_flash

/* ============================================================================
 * bool __wrap_at_nvm_sys_msg_set(const void *record)
 *   return (un_at17_name && !un_at17_flash) || __real_at_nvm_sys_msg_set(record);
 * ============================================================================ */
    .align 4
    .global __wrap_at_nvm_sys_msg_set
    .type   __wrap_at_nvm_sys_msg_set, @function
__wrap_at_nvm_sys_msg_set:
    l32r    a3, .Lst
    l32i.n  a4, a3, 0               /* un_at17_name */
    beqz.n  a4, 1f
    l32i.n  a4, a3, 4               /* un_at17_flash */
    bnez.n  a4, 1f
    movi.n  a2, 1
    ret.n
1:  l32r    a3, .Lreal_nvm_sysmsg
    jx      a3
    .size __wrap_at_nvm_sys_msg_set, . - __wrap_at_nvm_sys_msg_set

/* ============================================================================
 * esp_at_para_parse_result_type __wrap_esp_at_get_para_as_digit(
 *     int32_t index, int32_t *value)
 *
 * Swaps args 0/1 for +CWDHCP_CUR/_DEF and remaps 1.7 mode (index==1):
 *   0 -> 2 (AP), 1 -> 1 (STA), 2 -> 3 (both), other -> 0 (rejected).
 * ============================================================================ */
    .align 4
    .global __wrap_esp_at_get_para_as_digit
    .type   __wrap_esp_at_get_para_as_digit, @function
__wrap_esp_at_get_para_as_digit:
    addi    a1, a1, -16
    s32i.n  a0, a1, 12
    movi.n  a6, 0                   /* remap = 0 */
    srli    a4, a2, 1               /* (uint32_t)index > 1u ? */
    bnez.n  a4, .Ldig_call
    l32r    a4, .Lst
    l32i.n  a4, a4, 0               /* un_at17_name */
    beqz.n  a4, .Ldig_call
    l8ui    a5, a4, 3
    addi    a5, a5, -68             /* 'D' */
    bnez.n  a5, .Ldig_call
    l8ui    a5, a4, 7               /* !name[7] (exclude +CWDHCPS) */
    bnez.n  a5, .Ldig_call
    mov.n   a6, a2                  /* remap = orig index (1 iff mode arg) */
    movi.n  a4, 1
    xor     a2, a2, a4              /* index ^ 1 */
.Ldig_call:
    s32i.n  a6, a1, 8               /* save remap flag */
    s32i.n  a3, a1, 4               /* save value ptr */
    call0   __real_esp_at_get_para_as_digit
    bnez.n  a2, .Ldig_ret           /* result != OK (0) */
    l32i.n  a4, a1, 8               /* remap flag */
    beqz.n  a4, .Ldig_ret
    l32i.n  a3, a1, 4               /* value ptr */
    l32i.n  a4, a3, 0               /* v = *value */
    bgeui   a4, 3, .Ldig_bad        /* invalid -> 0 */
    beqi    a4, 1, .Ldig_st         /* 1 -> 1 */
    srli    a4, a4, 1               /* 0 -> 0, 2 -> 1 */
    addi.n  a4, a4, 2               /* 0 -> 2, 2 -> 3 */
    j       .Ldig_st
.Ldig_bad:
    movi.n  a4, 0
.Ldig_st:
    s32i.n  a4, a3, 0
.Ldig_ret:
    l32i.n  a0, a1, 12
    addi    a1, a1, 16
    ret.n
    .size __wrap_esp_at_get_para_as_digit, . - __wrap_esp_at_get_para_as_digit

/* ============================================================================
 * void __wrap_at_port_print(char *line)
 *
 * When an AT 1.7 command is active and line starts with "<name>:":
 *   - +CWDHCP: swap reply bits '1' <-> '2' at line[8].
 *   - +CWJAP:  drop the trailing 4 comma-separated 2.x fields, keeping "\r\n".
 *   - Re-insert "_CUR" or "_DEF" suffix before ':' via malloc + __real_at_port_print.
 * ============================================================================ */
    .align 4
    .global __wrap_at_port_print
    .type   __wrap_at_port_print, @function
__wrap_at_port_print:
    addi    a1, a1, -48
    s32i.n  a0, a1, 44
    s32i.n  a12, a1, 40
    s32i.n  a13, a1, 36
    s32i.n  a14, a1, 32
    s32i.n  a15, a1, 28
    mov.n   a12, a2                 /* a12 = line */
    movi.n  a13, 0                  /* a13 = renamed (NULL) */
    beqz.n  a2, .Lpp_print          /* line == NULL */
    l32r    a3, .Lst
    l32i.n  a3, a3, 0               /* name */
    beqz.n  a3, .Lpp_print          /* name == NULL */
    l8ui    a6, a3, 0
    beqz.n  a6, .Lpp_print          /* empty name */
    mov.n   a4, a3                  /* p = name */
    mov.n   a5, a2                  /* q = line */
.Lpp_cmp:
    l8ui    a6, a4, 0
    l8ui    a7, a5, 0
    beqz.n  a6, .Lpp_end
    bne     a6, a7, .Lpp_print
    addi.n  a4, a4, 1
    addi.n  a5, a5, 1
    j       .Lpp_cmp
.Lpp_end:
    addi    a7, a7, -58             /* line[length] == ':' */
    beqz.n  a7, .Lpp_matched

.Lpp_print:
    mov.n   a2, a12
    call0   __real_at_port_print
    mov.n   a2, a13
    call0   free
    j       .L_ret48

.Lpp_matched:
    mov.n   a13, a3                 /* a13 = name (temporarily; replaced by renamed) */
    mov.n   a14, a4                 /* a14 = name + length */
    mov.n   a15, a5                 /* a15 = line + length */

    /* Scan to end of line via ROM strlen -> a7 = line + strlen(line) */
    mov.n   a2, a15
    call0   strlen
    add.n   a7, a15, a2
    l8ui    a6, a13, 3              /* name[3] */
    addi    a8, a6, -68             /* 'D': +CWDHCP / +CWDHCPS */
    bnez.n  a8, .Lpp_chk_j
    l8ui    a8, a13, 7              /* !name[7] => +CWDHCP only */
    bnez.n  a8, .Lpp_alloc
    l8ui    a8, a12, 8              /* line[8] */
    addi    a9, a8, -49             /* '1' */
    bgeui   a9, 2, .Lpp_alloc
    movi.n  a9, 3
    xor     a8, a8, a9
    s8i     a8, a12, 8
    j       .Lpp_alloc

.Lpp_chk_j:
    addi    a8, a6, -74             /* 'J': +CWJAP */
    bnez.n  a8, .Lpp_alloc
    mov.n   a2, a7                  /* backward scan from NUL */
    movi.n  a9, 4                   /* trim 4 trailing comma-separated fields */
.Lpp_jloop:
    beq     a2, a12, .Lpp_alloc     /* < 4 commas (e.g. error code): leave alone */
    addi.n  a2, a2, -1
    l8ui    a10, a2, 0
    addi    a10, a10, -44           /* ',' */
    bnez.n  a10, .Lpp_jloop
    addi.n  a9, a9, -1
    bnez.n  a9, .Lpp_jloop
    call0   .L_crlf                 /* writes "\r\n\0" at a2[0..2] */
    addi.n  a7, a2, 2               /* updated end pointer */

.Lpp_alloc:
    sub     a2, a7, a12             /* strlen(line) */
    addi.n  a2, a2, 5               /* + strlen("_CUR") + NUL */
    call0   malloc
    mov.n   a3, a13                 /* src = name */
    mov.n   a13, a2                 /* a13 = renamed (or NULL) */
    beqz.n  a2, .Lpp_print
    mov.n   a12, a2                 /* line = renamed */
    call0   .L_stpcpy               /* copy name */
    movi.n  a4, 95                  /* '_' */
    s8i     a4, a2, 0
    addi.n  a2, a2, 1
    addi.n  a3, a14, 1              /* "CUR" or "DEF" */
    call0   .L_stpcpy
    mov.n   a3, a15                 /* ":..." */
    call0   .L_stpcpy
    j       .Lpp_print
    .size __wrap_at_port_print, . - __wrap_at_port_print

/* ============================================================================
 * uint8_t __wrap_at_cmd_process(void *record, uint32_t length)
 * ============================================================================ */
    .align 4
    .global __wrap_at_cmd_process
    .type   __wrap_at_cmd_process, @function
__wrap_at_cmd_process:
    addi    a1, a1, -48
    s32i.n  a0, a1, 44
    s32i.n  a12, a1, 40
    s32i.n  a13, a1, 36
    s32i.n  a14, a1, 32
    s32i.n  a15, a1, 28
    s32i.n  a2, a1, 24              /* record */
    s32i.n  a3, a1, 20              /* length */
    beqz.n  a2, .Lcmd_stock
    l32i.n  a12, a2, 0              /* a12 = name = *(char **)record */
    beqz.n  a12, .Lcmd_stock
    l8ui    a15, a2, 5              /* a15 = type (byte 5 of record) */
    mov.n   a2, a12
    call0   strlen
    movi.n  a7, 9
    bltu    a2, a7, .Lcmd_stock
    add.n   a13, a12, a2
    addi    a13, a13, -4            /* a13 = suffix = name + size - 4 */

    /* Check suffix[0] == '_' and suffix in "_CUR_DEF" */
    l8ui    a7, a13, 0
    addi    a7, a7, -95             /* '_' */
    bnez.n  a7, .Lcmd_stock
    l32r    a2, .Lnames_ptr
    addi    a2, a2, CURDEF_OFF      /* "_CUR_DEF" */
    mov.n   a3, a13
    call0   strstr
    beqz.n  a2, .Lcmd_stock

    /* flash = (suffix[1] == 'D'); match "+NAME+" against .Lnames */
    l8ui    a7, a13, 1              /* 'C' (67) or 'D' (68) */
    addi    a14, a7, -67            /* a14 = flash (0 or 1) */
    movi.n  a6, 43                  /* '+' */
    s8i     a6, a13, 0
    movi.n  a6, 0
    s8i     a6, a13, 1
    l32r    a2, .Lnames_ptr
    beqz.n  a14, .Lcmd_strstr
    addi.n  a2, a2, 10              /* skip "+CWCOUNTRY" for _DEF */
.Lcmd_strstr:
    mov.n   a3, a12
    call0   strstr
    movi.n  a6, 95                  /* '_' */
    s8i     a6, a13, 0
    addi    a6, a14, 67             /* 'C' + flash */
    s8i     a6, a13, 1
    bnez.n  a2, .Lcmd_known

.Lcmd_stock:
    l32i.n  a2, a1, 24
    l32i.n  a3, a1, 20
    call0   __real_at_cmd_process
    j       .L_ret48

.Lcmd_known:
    /* +CIPDNS query: size==11 (suffix-name==7) && name[4]=='D' && type==2 */
    bnei    a15, 2, .Lcmd_run
    sub     a6, a13, a12
    bnei    a6, 7, .Lcmd_run
    l8ui    a6, a12, 4
    addi    a6, a6, -68             /* 'D' */
    bnez.n  a6, .Lcmd_run

    /* Inline +CIPDNS query: print "<name>:<ip>\r\n" per non-any server 0..1 */
    addi    a1, a1, -64             /* 0..63 line[64] */
    movi.n  a13, 0                  /* i = 0 */
.Ldns_loop:
    mov.n   a2, a13
    call0   dns_getserver
    beqz.n  a2, .Ldns_next
    l32i.n  a4, a2, 0
#ifdef CONFIG_LWIP_IPV6
    l8ui    a3, a2, 20              /* offsetof(ip_addr_t, type) */
    bnei    a3, 6, .Ldns_chk4       /* IPADDR_TYPE_V6 == 6 */
    l32i.n  a5, a2, 4
    or      a4, a4, a5
    l32i.n  a5, a2, 8
    or      a4, a4, a5
    l32i.n  a5, a2, 12
    or      a4, a4, a5
.Ldns_chk4:
#endif
    beqz.n  a4, .Ldns_next
    call0   ipaddr_ntoa             /* returns char * in a2 */
    mov.n   a14, a2                 /* save ntoa string ptr */
    mov.n   a2, a1                  /* dst = line */
    mov.n   a3, a12                 /* src = name */
    call0   .L_stpcpy
    movi.n  a4, 58                  /* ':' */
    s8i     a4, a2, 0
    addi.n  a2, a2, 1
    mov.n   a3, a14                 /* ipaddr_ntoa(ip) */
    call0   .L_stpcpy
    call0   .L_crlf
    mov.n   a2, a1
    call0   __real_at_port_print
.Ldns_next:
    addi.n  a13, a13, 1
    bnei    a13, 2, .Ldns_loop
    addi    a1, a1, 64
    movi.n  a2, 0                   /* ESP_AT_RESULT_CODE_OK */
    j       .L_ret48

.Lcmd_run:
    call0   un_wifi_storage
    s32i.n  a2, a1, 16              /* save before */
    movi.n  a2, 1
    xor     a2, a2, a14             /* flash ? FLASH(0) : RAM(1) */
    call0   esp_wifi_set_storage
    beqz.n  a2, .Lcmd_disp
    movi.n  a2, 1                   /* ESP_AT_RESULT_CODE_ERROR */
    j       .L_ret48

.Lcmd_disp:
    movi.n  a6, 0
    s8i     a6, a13, 0              /* suffix[0] = '\0' */
    l32r    a7, .Lst
    s32i.n  a12, a7, 0              /* un_at17_name = name */
    s32i.n  a14, a7, 4              /* un_at17_flash = flash */

    l32i.n  a2, a1, 24              /* record */
    l32i.n  a3, a1, 20              /* length */
    call0   __real_at_cmd_process
    mov.n   a6, a15                 /* a6 = type */
    mov.n   a15, a2                 /* a15 = result (preserved across cleanup) */

    /* +SYSMSG_DEF setup save: result==OK && flash && type==3 && name[1]=='S' */
    bnez.n  a2, .Lcmd_cleanup
    beqz.n  a14, .Lcmd_cleanup
    bnei    a6, 3, .Lcmd_cleanup
    l8ui    a6, a12, 1
    addi    a6, a6, -83             /* 'S' */
    bnez.n  a6, .Lcmd_cleanup
    call0   at_get_sys_msg
    s32i.n  a2, a1, 0               /* uint32_t value = at_get_sys_msg() */
    mov.n   a2, a1                  /* &value */
    call0   __real_at_nvm_sys_msg_set
    movi.n  a6, 2                   /* ESP_AT_RESULT_CODE_FAIL */
    moveqz  a15, a6, a2

.Lcmd_cleanup:
    l32r    a7, .Lst
    movi.n  a6, 0
    s32i.n  a6, a7, 0               /* un_at17_name = NULL */
    movi.n  a6, 95                  /* '_' */
    s8i     a6, a13, 0              /* restore suffix[0] */
    l32i.n  a2, a1, 16              /* before */
    call0   esp_wifi_set_storage
    mov.n   a2, a15                 /* result */

/* Shared 48-byte epilogue for __wrap_at_port_print and __wrap_at_cmd_process */
.L_ret48:
    l32i.n  a0, a1, 44
    l32i.n  a12, a1, 40
    l32i.n  a13, a1, 36
    l32i.n  a14, a1, 32
    l32i.n  a15, a1, 28
    addi    a1, a1, 48
    ret.n
    .size __wrap_at_cmd_process, . - __wrap_at_cmd_process

#endif
