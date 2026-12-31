"""Test the AT 1.7 _CUR/_DEF command names (C reference + Xtensa LX106 ASM) and AT+RESTORE baud."""
from pathlib import Path
import shutil, subprocess, tempfile

root = Path(__file__).resolve().parents[1]
source = (root / 'firmware/un_saved_link.inc').read_text()
start = source.index('void __real_at_nvm_restore(void);')
wrap = source[start:source.index('#endif', start)]

XTENSA_START_S = r'''
    .section .ResetVector.text, "ax"
    .global _start
    .align 4
_start:
    j 1f
    .align 4
    .literal_position
1:  movi a0, _main_entry
    jx a0

    .text
    .align 4
    .literal_position
_main_entry:
    movi a1, _stack_top
    movi a2, _bss_start
    movi a3, _bss_end
    movi.n a4, 0
    bgeu a2, a3, 3f
2:  s32i.n a4, a2, 0
    addi.n a2, a2, 4
    bltu a2, a3, 2b
3:
    call0 main
    mov a3, a2
    movi a2, 1          /* SYS_exit */
    simcall
4:  j 4b

    .global _sim_exit
    .align 4
_sim_exit:
    mov.n a3, a2
    movi a2, 1
    simcall
    j _sim_exit

    .global _sim_write
    .align 4
_sim_write:
    mov.n a5, a3
    mov.n a4, a2
    movi.n a3, 1
    movi.n a2, 4
    simcall
    ret.n
'''

XTENSA_STUBS_C = r'''
#include <reent.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
extern void _sim_exit(int code);
extern int _sim_write(const void *buf, size_t n);
static struct _reent g_reent = _REENT_INIT(g_reent);
struct _reent *__getreent(void) { return &g_reent; }
int pthread_setcancelstate(int state, int *oldstate) { (void)state; (void)oldstate; return 0; }
static uint8_t heap[131072];
static size_t heap_pos;
void *malloc(size_t n) {
    n = (n + 7u) & ~7u;
    if (heap_pos + n > sizeof(heap)) return NULL;
    void *p = heap + heap_pos;
    heap_pos += n;
    return p;
}
void free(void *p) { (void)p; }
void abort(void) { _sim_exit(99); for (;;) {} }
void __assert_func(const char *f, int l, const char *fn, const char *e) {
    (void)f; (void)l; (void)fn;
    _sim_write("ASSERT FAIL: ", 13);
    _sim_write(e, strlen(e));
    _sim_write("\n", 1);
    _sim_exit(98);
}
int puts(const char *s) {
    _sim_write(s, strlen(s));
    _sim_write("\n", 1);
    return 0;
}
_ssize_t _write_r(struct _reent *r, int fd, const void *buf, size_t len) { (void)r; (void)fd; return _sim_write(buf, len); }
int _close_r(struct _reent *r, int fd) { (void)r; (void)fd; return 0; }
int _fstat_r(struct _reent *r, int fd, struct stat *st) { (void)r; (void)fd; (void)st; return 0; }
int _isatty_r(struct _reent *r, int fd) { (void)r; (void)fd; return 1; }
_off_t _lseek_r(struct _reent *r, int fd, _off_t off, int w) { (void)r; (void)fd; (void)off; (void)w; return 0; }
_ssize_t _read_r(struct _reent *r, int fd, void *buf, size_t len) { (void)r; (void)fd; (void)buf; (void)len; return 0; }
void *_sbrk_r(struct _reent *r, ptrdiff_t incr) { (void)r; return malloc((size_t)(incr > 0 ? incr : 0)); }
int _kill_r(struct _reent *r, int pid, int sig) { (void)r; (void)pid; (void)sig; _sim_exit(97); return 0; }
int _getpid_r(struct _reent *r) { (void)r; return 1; }
'''

XTENSA_SIM_LD = r'''
ENTRY(_start)
MEMORY {
  rom (rx)  : ORIGIN = 0xfe000000, LENGTH = 1M
  ram (rwx) : ORIGIN = 0xd0001000, LENGTH = 4M
}
SECTIONS {
  .ResetVector.text 0xfe000000 : { *(.ResetVector.text) } > rom
  .text 0xd0001000 : { *(.literal .literal.* .text .text.*) } > ram
  .rodata : { *(.rodata .rodata.*) } > ram
  .data : { *(.data .data.*) } > ram
  .bss : {
    . = ALIGN(4);
    _bss_start = .;
    *(.bss .bss.* COMMON)
    . = ALIGN(4);
    _bss_end = .;
  } > ram
  _stack_top = 0xd03f0000;
}
'''


def run_xtensa_qemu(directory: Path) -> None:
    cc = Path.home() / 'esp/xtensa-lx106-elf/bin/xtensa-lx106-elf-gcc'
    if not cc.exists():
        found = shutil.which('xtensa-lx106-elf-gcc')
        cc = Path(found) if found else None
    qemu = shutil.which('qemu-system-xtensa')
    if not cc or not qemu:
        return
    (directory / 'start.S').write_text(XTENSA_START_S)
    (directory / 'stubs.c').write_text(XTENSA_STUBS_C)
    (directory / 'sim.ld').write_text(XTENSA_SIM_LD)
    for label, extra in (('IPv4', []), ('IPv6', ['-DCONFIG_LWIP_IPV6=1'])):
        asm_o = directory / f'un_at17_asm_{label}.o'
        elf = directory / f'test_at17_xtensa_{label}.elf'
        subprocess.run([
            str(cc), '-DUN_AT17_ASM_TEST=1', *extra,
            '-Wa,--text-section-literals', '-Wa,--longcalls', '-Wa,--no-target-align',
            '-c', str(root / 'firmware/un_at17_xtensa.S'), '-o', str(asm_o),
        ], check=True)
        subprocess.run([
            str(cc), '-nostartfiles', '-Os', '-std=gnu11', '-Wall', '-Wextra', '-Werror',
            '-mtext-section-literals', '-mlongcalls',
            '-DUN_AT17_HOST_TEST=1', '-DUN_AT17_USE_ASM=1', *extra,
            '-Wl,--gc-sections', '-T', str(directory / 'sim.ld'),
            str(directory / 'start.S'), str(directory / 'stubs.c'),
            str(root / 'tests/test_at17.c'), str(asm_o),
            '-lc', '-lgcc', '-o', str(elf),
        ], check=True)
        subprocess.run([
            qemu, '-M', 'sim', '-cpu', 'dc232b', '-icount', 'shift=0',
            '-nographic', '-monitor', 'none', '-serial', 'stdio',
            '-semihosting', '-kernel', str(elf),
        ], check=True, timeout=15)
        print(f'PASS: Xtensa LX106 QEMU verification of un_at17_xtensa.S ({label})')


with tempfile.TemporaryDirectory(prefix='un-at17-') as directory:
    d = Path(directory)
    for flags in (['-Os'], ['-O1', '-g', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie']):
        for name in ('test_at17', 'test_restore_baud'):
            target = d / name
            (d / 'restore_wrap.inc').write_text(wrap)
            subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', *flags, '-DUN_AT17_HOST_TEST=1',
                            '-I' + directory, '-I' + str(root / 'include'), '-I' + str(root / 'firmware'),
                            str(root / 'tests' / (name + '.c')), '-o', str(target)], check=True)
            subprocess.run([str(target)], check=True)
    # Also test C reference under CONFIG_LWIP_IPV6=1 on host.
    v6_target = d / 'test_at17_v6'
    subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-O1', '-g',
                    '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie',
                    '-DUN_AT17_HOST_TEST=1', '-DCONFIG_LWIP_IPV6=1',
                    '-I' + directory, '-I' + str(root / 'include'), '-I' + str(root / 'firmware'),
                    str(root / 'tests/test_at17.c'), '-o', str(v6_target)], check=True)
    subprocess.run([str(v6_target)], check=True)
    run_xtensa_qemu(d)
