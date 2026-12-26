/* vmcc.h - intrinsics and runtime functions for the coprocessor VM.
 *
 * Under vmcc (__VMCC__ defined) the intrinsics are built in. Under a host
 * compiler this header supplies equivalent C, so the same game code can be
 * built and tested natively.
 */
#ifndef VMCC_H
#define VMCC_H

#ifdef __VMCC__

/* __yield()       stop this VM step; the next VM_STEP resumes after it
 * __halt()        stop the program
 * __mulq(a, b)    Q16.16 multiply: (a * b) >> 16 with a 64-bit product
 * __divq(a, b)    Q16.16 divide:   (a << 16) / b; b == 0 faults the VM
 * __fb_draw(p, n) run n bytes of COPROC_FB_OP_* records at p (SYS FB_DRAW);
 *                 returns 0 or a COPROC_ERR_* code
 * __apu_write(p,n)run n bytes of COPROC_APU_W_* records at p (SYS APU_WRITE)
 * __memop(op,d,s,n) native memcpy(0)/memset(1)/memcmp(2)/slot_copy(3)
 * __slot_copy(ds,doff,ss,soff,n) copy n bytes between arena slots (0xFF=VM data)
 * __cpu_step(cyc,fl) step active native CPU core from inside VM (returns cycles)
 * __cpu_irq(type,v)  assert IRQ/NMI/level on active native CPU core from VM
 * __flash_read(off, dst, n) read n bytes from ESP Flash at off into data-slot dst (SYS FLASH_READ)
 * __net_io(op,a,b,c) universal raw LAN TCP/UDP socket syscall (COPROC_VM_SYS_NET)
 *                    op: 0=OPEN_TCP(ip,port,tmo) 1=SEND(buf,len,0)
 *                        2=RECV(buf,cap,fl) 3=CLOSE 4=MY_IP 5=OPEN_UDP(ip,port,tmo)
 * __dispatch(op, in, ilen, out, ocap) invoke a coprocessor command (SYS DISPATCH)
 */
#define __slot_copy(ds, doff, ss, soff, n) \
    __memop(3 | (((ss) & 0xFF) << 8) | (((ds) & 0xFF) << 16), (doff), (soff), (n))
void *memcpy(void *dst, const void *src, unsigned n);
void *memset(void *dst, int c, unsigned n);
int memcmp(const void *a, const void *b, unsigned n);
unsigned strlen(const char *s);
int strcmp(const char *a, const char *b);

#else /* host build */

#include <stdint.h>
#include <string.h>

static inline void __vmcc_host_yield(void) {}
static inline int __mulq(int a, int b) { return (int)(((int64_t)a * b) >> 16); }
static inline int __divq(int a, int b) { return (int)(((int64_t)a * 65536) / b); }
#define __yield() __vmcc_host_yield()
#define __halt() ((void)0)
/* The host program supplies this, for example by sending COPROC_CMD_FB_DRAW
 * to a coproc_ctx_t built from src/uzenet_coproc.c. */
int __vmcc_host_fb_draw(const void *p, unsigned n);
#define __fb_draw(p, n) __vmcc_host_fb_draw((p), (unsigned)(n))
int __vmcc_host_apu_write(const void *p, unsigned n);
#define __apu_write(p, n) __vmcc_host_apu_write((p), (unsigned)(n))
int __vmcc_host_flash_read(unsigned off, void *dst, unsigned n);
#define __flash_read(off, dst, n) __vmcc_host_flash_read((unsigned)(off), (dst), (unsigned)(n))
int __vmcc_host_dispatch(unsigned op, const void *in, unsigned ilen, void *out, unsigned ocap);
#define __dispatch(op, in, ilen, out, ocap) __vmcc_host_dispatch((unsigned)(op), (in), (unsigned)(ilen), (out), (unsigned)(ocap))
int __vmcc_host_cpu_step(unsigned cycles, unsigned flags);
#define __cpu_step(c, f) __vmcc_host_cpu_step((unsigned)(c), (unsigned)(f))
int __vmcc_host_cpu_irq(unsigned irq_type, unsigned vec);
#define __cpu_irq(t, v) __vmcc_host_cpu_irq((unsigned)(t), (unsigned)(v))
int __vmcc_host_net_io(unsigned op, uintptr_t a, unsigned b, unsigned c);
#define __net_io(op, a, b, c) __vmcc_host_net_io((unsigned)(op), (uintptr_t)(a), (unsigned)(b), (unsigned)(c))

#endif

typedef int fixed;   /* Q16.16 */
#define FIX(x)      ((fixed)((x) * 65536))
#define FIX_INT(f)  ((f) >> 16)
#define FIX_ONE     65536

#endif
