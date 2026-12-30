/* Commodore PET 2001 PIA1 / PIA2 / VIA I/O + VBlank + Timers for UzeNet Coprocessor VM.
 * Compiled with vmcc.py to bytecode and invoked by COPROC_IO_HOOK_VM on $E800-$EFFF
 * reads/writes and scheduled cycle-accurate timer/VBlank ticks. */
#include "vmcc.h"

#define PET_CYCLES_PER_VBLANK 16667u
#define PET_VBLANK_FALL_CYCLE 5000u

#define PET_IO_BASE  0xE800u
#define PET_PIA1_PA  0x10u
#define PET_PIA1_CRA 0x11u
#define PET_PIA1_PB  0x12u
#define PET_PIA1_CRB 0x13u
#define PET_PIA2_PA  0x20u
#define PET_PIA2_CRA 0x21u
#define PET_PIA2_PB  0x22u
#define PET_PIA2_CRB 0x23u
#define PET_VIA_DRB  0x40u
#define PET_VIA_DRA  0x41u
#define PET_VIA_DDRB 0x42u
#define PET_VIA_DDRA 0x43u
#define PET_VIA_T1CL 0x44u
#define PET_VIA_T1CH 0x45u
#define PET_VIA_T1LL 0x46u
#define PET_VIA_T1LH 0x47u
#define PET_VIA_T2CL 0x48u
#define PET_VIA_T2CH 0x49u
#define PET_VIA_SR   0x4Au
#define PET_VIA_ACR  0x4Bu
#define PET_VIA_PCR  0x4Cu
#define PET_VIA_IFR  0x4Du
#define PET_VIA_IER  0x4Eu
#define PET_VIA_ANH  0x4Fu

typedef struct {
    unsigned int addr;
    unsigned int value;
    unsigned int op;
    unsigned int cycle;
    unsigned int ctl;
    unsigned int next_event_cycle;
} pet_io_mbox_t;

/* Host-visible globals (offsets exported by vmcc into pet_io_vm_gen.h). */
pet_io_mbox_t io_mbox;
unsigned char host_keyrows[10];
unsigned char host_charset;
unsigned char host_blank;

/* IEEE-488 (PIA2 + VIA) Device #8 mailbox shared with AVR host */
unsigned char host_ieee_present;
unsigned char host_ieee_cmd;    /* 0=idle, 1=OPEN, 2=CLOSE, 3=REFILL, 4=EXEC */
unsigned char host_ieee_sa;     /* secondary address 0..15 */
unsigned char host_ieee_fn_len; /* bytes in host_ieee_fn */
unsigned char host_ieee_pos;    /* read cursor in host_ieee_buf */
unsigned char host_ieee_len;    /* valid bytes in host_ieee_buf */
unsigned char host_ieee_eof;    /* 1 if EOF after host_ieee_len */
unsigned char host_ieee_pad;
unsigned char host_ieee_fn[20];
unsigned char host_ieee_buf[128];

/* Internal PIA1/PIA2/VIA state */
static unsigned char pia1_pa_in, pia1_pa_out, pia1_ddra, pia1_cra;
static unsigned char pia1_pb_in, pia1_pb_out, pia1_ddrb, pia1_crb;
static unsigned char pia1_ca2, pia1_cb1;

static unsigned char pia2_pa_in, pia2_pa_out, pia2_ddra, pia2_cra;
static unsigned char pia2_pb_in, pia2_pb_out, pia2_ddrb, pia2_crb;

static unsigned char via_drb_in, via_drb_out, via_dra_in, via_dra_out;
static unsigned char via_ddrb, via_ddra;
static unsigned char via_t1cl, via_t1ch, via_t1_1shot, via_t1ll, via_t1lh;
static unsigned char via_t2cl, via_t2ch, via_t2_1shot, via_t2ll;
static unsigned char via_sr, via_acr, via_pcr, via_ifr, via_ier;

static unsigned int video_cycle;
static unsigned int last_cycle;
static unsigned char irq_signal;
static unsigned char host_trap_pending;
static unsigned char ieee_trap_pending;

/* IEEE-488 (GPIB) Device #8 hardware state machine (PIA2 + VIA + PIA1 EOI) */
#define IEEE_ROLE_IDLE        0u
#define IEEE_ROLE_LISTEN      1u
#define IEEE_ROLE_TALK        2u

#define IEEE_TALK_IDLE        0u
#define IEEE_TALK_WAIT_NRFD   1u
#define IEEE_TALK_DAV_LOW     2u
#define IEEE_TALK_WAIT_NDAC_L 3u

#define IEEE_CMD_NONE         0u
#define IEEE_CMD_OPEN         1u
#define IEEE_CMD_CLOSE        2u
#define IEEE_CMD_REFILL       3u
#define IEEE_CMD_EXEC         4u

static unsigned char ieee_role;
static unsigned char ieee_sa;
static unsigned char ieee_sec_op;
static unsigned char ieee_talk_phase;
static unsigned char ieee_talk_sa_dirty;
static unsigned char ieee_prev_atn;
static unsigned char ieee_prev_dav;
static unsigned char ieee_dev_dav;
static unsigned char ieee_dev_nrfd;
static unsigned char ieee_dev_ndac;
static unsigned char ieee_dev_eoi;
static unsigned char ieee_dev_dio;

static unsigned char pet_ieee_atn_out(void)
{
    return (unsigned char)(((via_drb_out & 0x04u) != 0u) ? 1u : 0u);
}

static unsigned char pet_ieee_nrfd_out(void)
{
    return (unsigned char)(((via_drb_out & 0x02u) != 0u) ? 1u : 0u);
}

static unsigned char pet_ieee_ndac_out(void)
{
    return (unsigned char)(((pia2_cra & 0x38u) == 0x30u) ? 0u : 1u);
}

static unsigned char pet_ieee_dav_out(void)
{
    return (unsigned char)(((pia2_crb & 0x38u) == 0x30u) ? 0u : 1u);
}

static unsigned char pet_ieee_eoi_out(void)
{
    return (unsigned char)(((pia1_cra & 0x38u) == 0x30u) ? 0u : 1u);
}

static void pet_ieee_reset(void)
{
    ieee_role = IEEE_ROLE_IDLE;
    ieee_sa = 0u;
    ieee_sec_op = 0u;
    ieee_talk_phase = IEEE_TALK_IDLE;
    ieee_talk_sa_dirty = 0u;
    ieee_prev_atn = 1u;
    ieee_prev_dav = 1u;
    ieee_dev_dav = 1u;
    ieee_dev_nrfd = 1u;
    ieee_dev_ndac = 1u;
    ieee_dev_eoi = 1u;
    ieee_dev_dio = 0xFFu;
    ieee_trap_pending = 0u;
    host_ieee_cmd = IEEE_CMD_NONE;
    host_ieee_sa = 0u;
    host_ieee_fn_len = 0u;
    host_ieee_pos = 0u;
    host_ieee_len = 0u;
    host_ieee_eof = 1u;
}

static void pet_ieee_present_byte(void)
{
    unsigned char b;
    if (host_ieee_pos < host_ieee_len) {
        b = host_ieee_buf[host_ieee_pos];
        host_ieee_pos = (unsigned char)(host_ieee_pos + 1u);
        ieee_dev_dio = (unsigned char)(~b);
        ieee_dev_eoi = ((host_ieee_pos >= host_ieee_len) && (host_ieee_eof != 0u)) ? 0u : 1u;
        ieee_dev_dav = 0u;
        ieee_talk_phase = IEEE_TALK_DAV_LOW;
    } else if (host_ieee_eof == 0u) {
        host_ieee_cmd = IEEE_CMD_REFILL;
        host_ieee_sa = ieee_sa;
        ieee_talk_sa_dirty = 0u;
        ieee_trap_pending = 1u;
    }
}

static void pet_ieee_poll_talk(void)
{
    unsigned char nrfd;
    unsigned char ndac;

    if ((host_ieee_present == 0u) || (ieee_role != IEEE_ROLE_TALK)) {
        return;
    }
    if (pet_ieee_atn_out() == 0u) {
        return;
    }
    nrfd = pet_ieee_nrfd_out();
    ndac = pet_ieee_ndac_out();

    if (ieee_talk_phase == IEEE_TALK_WAIT_NRFD) {
        if (ieee_talk_sa_dirty != 0u) {
            host_ieee_cmd = IEEE_CMD_REFILL;
            host_ieee_sa = ieee_sa;
            ieee_talk_sa_dirty = 0u;
            ieee_trap_pending = 1u;
            return;
        }
        if (nrfd != 0u) {
            pet_ieee_present_byte();
        }
    } else if (ieee_talk_phase == IEEE_TALK_DAV_LOW) {
        if (ndac != 0u) {
            ieee_dev_dav = 1u;
            ieee_dev_eoi = 1u;
            ieee_dev_dio = 0xFFu;
            ieee_talk_phase = IEEE_TALK_WAIT_NDAC_L;
        }
    } else if (ieee_talk_phase == IEEE_TALK_WAIT_NDAC_L) {
        if (ndac == 0u) {
            ieee_talk_phase = IEEE_TALK_WAIT_NRFD;
            if (nrfd != 0u) {
                pet_ieee_present_byte();
            }
        }
    }
}

static void pet_ieee_handle_atn_byte(unsigned char cmd)
{
    unsigned char hi = (unsigned char)(cmd & 0xE0u);
    unsigned char hi4 = (unsigned char)(cmd & 0xF0u);

    if (hi == 0x20u) {
        if (cmd == 0x3Fu) {
            /* UNLISTEN */
            if (ieee_role == IEEE_ROLE_LISTEN) {
                if (ieee_sec_op == 0xF0u) {
                    host_ieee_cmd = IEEE_CMD_OPEN;
                    host_ieee_sa = ieee_sa;
                    ieee_trap_pending = 1u;
                } else if (ieee_sec_op == 0xE0u) {
                    host_ieee_cmd = IEEE_CMD_CLOSE;
                    host_ieee_sa = ieee_sa;
                    ieee_trap_pending = 1u;
                } else if ((ieee_sec_op == 0x60u) && (ieee_sa == 15u) && (host_ieee_fn_len > 0u)) {
                    host_ieee_cmd = IEEE_CMD_EXEC;
                    host_ieee_sa = 15u;
                    ieee_trap_pending = 1u;
                }
            }
            ieee_role = IEEE_ROLE_IDLE;
            ieee_sec_op = 0u;
        } else if ((cmd & 0x1Fu) == 8u) {
            ieee_role = IEEE_ROLE_LISTEN;
            ieee_sa = 0u;
            ieee_sec_op = 0u;
        } else {
            ieee_role = IEEE_ROLE_IDLE;
            ieee_sec_op = 0u;
        }
    } else if (hi == 0x40u) {
        if (cmd == 0x5Fu) {
            /* UNTALK */
            ieee_role = IEEE_ROLE_IDLE;
            ieee_talk_phase = IEEE_TALK_IDLE;
        } else if ((cmd & 0x1Fu) == 8u) {
            ieee_role = IEEE_ROLE_TALK;
            ieee_sa = 0u;
            ieee_sec_op = 0u;
            ieee_talk_phase = IEEE_TALK_IDLE;
            ieee_talk_sa_dirty = 1u;
        } else {
            ieee_role = IEEE_ROLE_IDLE;
            ieee_talk_phase = IEEE_TALK_IDLE;
        }
    } else if (hi4 == 0x60u) {
        if (ieee_role != IEEE_ROLE_IDLE) {
            ieee_sa = (unsigned char)(cmd & 0x0Fu);
            ieee_sec_op = 0x60u;
            if ((ieee_role == IEEE_ROLE_LISTEN) && (ieee_sa == 15u)) {
                host_ieee_fn_len = 0u;
            }
            if (ieee_role == IEEE_ROLE_TALK) {
                ieee_talk_sa_dirty = 1u;
            }
        }
    } else if (hi4 == 0xE0u) {
        if (ieee_role == IEEE_ROLE_LISTEN) {
            ieee_sa = (unsigned char)(cmd & 0x0Fu);
            ieee_sec_op = 0xE0u;
        }
    } else if (hi4 == 0xF0u) {
        if (ieee_role == IEEE_ROLE_LISTEN) {
            ieee_sa = (unsigned char)(cmd & 0x0Fu);
            ieee_sec_op = 0xF0u;
            host_ieee_fn_len = 0u;
        }
    }
}

static void pet_ieee_update(void)
{
    unsigned char atn;
    unsigned char dav;
    unsigned char data_byte;

    if (host_ieee_present == 0u) {
        ieee_dev_dav = 1u;
        ieee_dev_nrfd = 1u;
        ieee_dev_ndac = 1u;
        ieee_dev_eoi = 1u;
        ieee_dev_dio = 0xFFu;
        return;
    }

    atn = pet_ieee_atn_out();
    dav = pet_ieee_dav_out();

    if (atn == 0u) {
        /* ATN asserted */
        if (ieee_prev_atn != 0u) {
            ieee_dev_dav = 1u;
            ieee_dev_eoi = 1u;
            ieee_dev_dio = 0xFFu;
            ieee_dev_nrfd = 1u;
            ieee_dev_ndac = 0u;
            ieee_talk_phase = IEEE_TALK_IDLE;
        }
        if ((ieee_prev_dav != 0u) && (dav == 0u)) {
            data_byte = (unsigned char)(~pia2_pb_out);
            pet_ieee_handle_atn_byte(data_byte);
            ieee_dev_nrfd = 0u;
            ieee_dev_ndac = 1u;
        } else if ((ieee_prev_dav == 0u) && (dav != 0u)) {
            ieee_dev_ndac = 0u;
            ieee_dev_nrfd = 1u;
        }
    } else {
        /* ATN released */
        if (ieee_prev_atn == 0u) {
            if (ieee_role == IEEE_ROLE_LISTEN) {
                ieee_dev_dav = 1u;
                ieee_dev_eoi = 1u;
                ieee_dev_dio = 0xFFu;
                ieee_dev_nrfd = 1u;
                ieee_dev_ndac = 0u;
            } else if (ieee_role == IEEE_ROLE_TALK) {
                ieee_dev_dav = 1u;
                ieee_dev_eoi = 1u;
                ieee_dev_dio = 0xFFu;
                ieee_dev_nrfd = 1u;
                ieee_dev_ndac = 1u;
                ieee_talk_phase = IEEE_TALK_WAIT_NRFD;
            } else {
                ieee_dev_dav = 1u;
                ieee_dev_nrfd = 1u;
                ieee_dev_ndac = 1u;
                ieee_dev_eoi = 1u;
                ieee_dev_dio = 0xFFu;
            }
        }
        if (ieee_role == IEEE_ROLE_LISTEN) {
            if ((ieee_prev_dav != 0u) && (dav == 0u)) {
                data_byte = (unsigned char)(~pia2_pb_out);
                if (((ieee_sec_op == 0xF0u) || ((ieee_sec_op == 0x60u) && (ieee_sa == 15u))) &&
                    (host_ieee_fn_len < 20u)) {
                    host_ieee_fn[host_ieee_fn_len] = data_byte;
                    host_ieee_fn_len = (unsigned char)(host_ieee_fn_len + 1u);
                }
                ieee_dev_nrfd = 0u;
                ieee_dev_ndac = 1u;
            } else if ((ieee_prev_dav == 0u) && (dav != 0u)) {
                ieee_dev_ndac = 0u;
                ieee_dev_nrfd = 1u;
            }
        } else if (ieee_role == IEEE_ROLE_TALK) {
            pet_ieee_poll_talk();
        }
    }

    ieee_prev_atn = atn;
    ieee_prev_dav = dav;
}

/* 6522 VIA CB2 audio state -> Coprocessor APU pin-stream integrator (SYS 0x03) */
#define APU_W_PIN_EDGE        0x0Du
#define APU_W_PIN_PATTERN     0x0Eu
#define APU_PIN_EDGE_STOP_PAT 0x02u
#define APU_PIN_PAT_MSB_FIRST 0x01u
#define APU_PIN_PAT_ROTATE    0x02u
#define APU_PIN_PAT_RESET     0x04u

typedef struct {
    unsigned char op;
    signed char   level;
    unsigned char flags;
    unsigned char reserved;
    unsigned int  cycle;
} apu_pin_edge_pkt_t;

typedef struct {
    unsigned char  op;
    unsigned char  pattern;
    unsigned char  bit_len;
    unsigned char  flags;
    unsigned short bit_period;
    signed char    hi_level;
    signed char    lo_level;
    unsigned int   cycle;
} apu_pin_pat_pkt_t;

static unsigned char cb2_mode_last;
static unsigned char cb2_sr_last;
static unsigned short cb2_per_last;
static signed char cb2_lvl_last;

static void pet_cb2_emit_edge(signed char level, unsigned char stop_pat)
{
    apu_pin_edge_pkt_t pkt;
    pkt.op = APU_W_PIN_EDGE;
    pkt.level = level;
    pkt.flags = stop_pat ? APU_PIN_EDGE_STOP_PAT : 0u;
    pkt.reserved = 0u;
    pkt.cycle = io_mbox.cycle;
    __apu_write(&pkt, sizeof(pkt));
    cb2_mode_last = 0u;
    cb2_lvl_last = level;
}

static void pet_cb2_sync(unsigned char reset_phase)
{
    unsigned char sr_mode = (unsigned char)((via_acr >> 2) & 7u);

    if (sr_mode == 4u) {
        /* Free-running Shift Register under Timer 2 low-latch control (standard PET sound) */
        unsigned short period = (unsigned short)(((unsigned int)via_t2ll + 2u) * 2u);
        if ((cb2_mode_last != 4u) || (cb2_sr_last != via_sr) ||
            (cb2_per_last != period) || (reset_phase != 0u)) {
            apu_pin_pat_pkt_t pkt;
            pkt.op = APU_W_PIN_PATTERN;
            pkt.pattern = via_sr;
            pkt.bit_len = 8u;
            pkt.flags = (unsigned char)(APU_PIN_PAT_MSB_FIRST | APU_PIN_PAT_ROTATE |
                        (reset_phase ? APU_PIN_PAT_RESET : 0u));
            pkt.bit_period = period;
            pkt.hi_level = 100;
            pkt.lo_level = -100;
            pkt.cycle = io_mbox.cycle;
            __apu_write(&pkt, sizeof(pkt));
            cb2_mode_last = 4u;
            cb2_sr_last = via_sr;
            cb2_per_last = period;
        }
        return;
    }

    if ((sr_mode == 5u) || (sr_mode == 6u)) {
        /* One-shot 8-bit shift out under T2 (mode 5) or Phi2 (mode 6) */
        if ((cb2_mode_last != sr_mode) || (reset_phase != 0u)) {
            unsigned short period = (sr_mode == 6u)
                ? 2u : (unsigned short)(((unsigned int)via_t2ll + 2u) * 2u);
            apu_pin_pat_pkt_t pkt;
            pkt.op = APU_W_PIN_PATTERN;
            pkt.pattern = via_sr;
            pkt.bit_len = 8u;
            pkt.flags = (unsigned char)(APU_PIN_PAT_MSB_FIRST | APU_PIN_PAT_RESET);
            pkt.bit_period = period;
            pkt.hi_level = 100;
            pkt.lo_level = -100;
            pkt.cycle = io_mbox.cycle;
            __apu_write(&pkt, sizeof(pkt));
            cb2_mode_last = sr_mode;
            cb2_sr_last = via_sr;
            cb2_per_last = period;
        }
        return;
    }

    if (sr_mode == 0u) {
        /* SR disabled: CB2 controlled directly by VIA_PCR bits 7..5 (bit-bang / PWM) */
        unsigned char pcr_cb2 = (unsigned char)(via_pcr & 0xE0u);
        signed char lvl = 0;
        if (pcr_cb2 == 0xE0u) lvl = 100;
        else if (pcr_cb2 == 0xC0u) lvl = -100;
        if ((cb2_mode_last != 0u) || (cb2_lvl_last != lvl)) {
            pet_cb2_emit_edge(lvl, (cb2_mode_last != 0u) ? 1u : 0u);
        }
        return;
    }

    /* Other SR modes (shift-in / external CB1 clock): mute pin output */
    if ((cb2_mode_last != 0u) || (cb2_lvl_last != 0)) {
        pet_cb2_emit_edge(0, 1u);
    }
}

static void pet_update_irq(void)
{
    unsigned char irq = 0u;
    if (((pia1_cra & 0x81u) == 0x81u) ||
        ((pia1_cra & 0x48u) == 0x48u) ||
        ((pia1_crb & 0x81u) == 0x81u) ||
        ((pia1_crb & 0x48u) == 0x48u)) {
        irq = 1u;
    }
    if ((via_ifr & via_ier & 0x7Fu) != 0u) {
        via_ifr = (unsigned char)(via_ifr | 0x80u);
        irq = 1u;
    } else {
        via_ifr = (unsigned char)(via_ifr & 0x7Fu);
    }
    irq_signal = irq;
}

static void pet_refresh_keyrow(void)
{
    unsigned int row = (unsigned int)(pia1_pa_out & 0x0Fu);
    if (row < 10u) {
        pia1_pb_in = host_keyrows[row];
    }
}

static void pet_sync(unsigned char sig)
{
    if (sig != pia1_cb1) {
        if ((((pia1_crb & 0x02u) != 0u) && (sig != 0u)) ||
            (((pia1_crb & 0x02u) == 0u) && (sig == 0u))) {
            pia1_crb = (unsigned char)(pia1_crb | 0x80u);
            if ((pia1_crb & 0x01u) != 0u) {
                pet_update_irq();
            }
        }
        pia1_cb1 = sig;
    }
    if (sig != 0u) {
        via_drb_in = (unsigned char)(via_drb_in | 0x20u);
    } else {
        via_drb_in = (unsigned char)(via_drb_in & 0xDFu);
    }
}

static void pet_advance(unsigned int cycles)
{
    unsigned int vnext;
    unsigned int count;
    unsigned int remain;
    unsigned int latch;
    unsigned int period;

    if (cycles == 0u) return;

    vnext = video_cycle + cycles;
    if ((video_cycle < PET_VBLANK_FALL_CYCLE) && (vnext >= PET_VBLANK_FALL_CYCLE)) {
        pet_sync(0u);
    }
    while (vnext >= PET_CYCLES_PER_VBLANK) {
        pet_sync(1u);
        vnext -= PET_CYCLES_PER_VBLANK;
        if (vnext >= PET_VBLANK_FALL_CYCLE) {
            pet_sync(0u);
        }
    }
    video_cycle = vnext;

    count = (unsigned int)via_t1cl | ((unsigned int)via_t1ch << 8);
    if (cycles <= count) {
        count -= cycles;
    } else {
        remain = cycles - (count + 1u);
        if ((via_acr & 0x40u) != 0u) {
            latch = (unsigned int)via_t1ll | ((unsigned int)via_t1lh << 8);
            via_t1_1shot = 1u;
            period = latch + 1u;
            if (remain >= period) {
                remain = remain % period;
            }
            count = (latch - remain) & 0xFFFFu;
        } else {
            count = (0xFFFFu - remain) & 0xFFFFu;
        }
        if (via_t1_1shot != 0u) {
            via_ifr = (unsigned char)(via_ifr | 0x40u);
            if ((via_ier & 0x40u) != 0u) {
                pet_update_irq();
            }
            via_t1_1shot = 0u;
        }
    }
    via_t1cl = (unsigned char)(count & 0xFFu);
    via_t1ch = (unsigned char)((count >> 8) & 0xFFu);

    if ((via_acr & 0x20u) == 0u) {
        count = (unsigned int)via_t2cl | ((unsigned int)via_t2ch << 8);
        if (cycles <= count) {
            count -= cycles;
        } else {
            remain = cycles - (count + 1u);
            count = (0xFFFFu - remain) & 0xFFFFu;
            if (via_t2_1shot != 0u) {
                via_ifr = (unsigned char)(via_ifr | 0x20u);
                if ((via_ier & 0x20u) != 0u) {
                    pet_update_irq();
                }
                via_t2_1shot = 0u;
            }
        }
        via_t2cl = (unsigned char)(count & 0xFFu);
        via_t2ch = (unsigned char)((count >> 8) & 0xFFu);
    }
}

static unsigned int pet_cycles_to_event(void)
{
    unsigned int delta;
    unsigned int count;

    if (video_cycle < PET_VBLANK_FALL_CYCLE) {
        delta = PET_VBLANK_FALL_CYCLE - video_cycle;
    } else {
        delta = PET_CYCLES_PER_VBLANK - video_cycle;
    }

    if (((via_ier & 0x40u) != 0u) &&
        (((via_acr & 0x40u) != 0u) || (via_t1_1shot != 0u))) {
        count = (unsigned int)via_t1cl | ((unsigned int)via_t1ch << 8);
        if (count < delta) {
            delta = count + 1u;
        }
    }

    if (((via_acr & 0x20u) == 0u) &&
        ((via_ier & 0x20u) != 0u) &&
        (via_t2_1shot != 0u)) {
        count = (unsigned int)via_t2cl | ((unsigned int)via_t2ch << 8);
        if (count < delta) {
            delta = count + 1u;
        }
    }

    return (delta == 0u) ? 1u : delta;
}

static unsigned char pet_io_read(unsigned int off)
{
    unsigned char val = 0xFFu;

    switch (off) {
    case PET_PIA1_PA:
        if ((pia1_cra & 0x04u) != 0u) {
            if ((pia1_cra & 0xC0u) != 0u) {
                pia1_cra = (unsigned char)(pia1_cra & 0x3Fu);
                pet_update_irq();
            }
            if ((pet_ieee_eoi_out() & ieee_dev_eoi) != 0u) {
                pia1_pa_in = (unsigned char)(pia1_pa_in | 0x40u);
            } else {
                pia1_pa_in = (unsigned char)(pia1_pa_in & 0xBFu);
            }
            val = (unsigned char)((pia1_pa_in & (unsigned char)(~pia1_ddra)) |
                                  (pia1_pa_out & pia1_ddra));
        } else {
            val = pia1_ddra;
        }
        break;
    case PET_PIA1_CRA:
        val = pia1_cra;
        break;
    case PET_PIA1_PB:
        if ((pia1_crb & 0x04u) != 0u) {
            if ((pia1_crb & 0xC0u) != 0u) {
                pia1_crb = (unsigned char)(pia1_crb & 0x3Fu);
                pet_update_irq();
            }
            pet_refresh_keyrow();
            val = (unsigned char)((pia1_pb_in & (unsigned char)(~pia1_ddrb)) |
                                  (pia1_pb_out & pia1_ddrb));
        } else {
            val = pia1_ddrb;
        }
        break;
    case PET_PIA1_CRB:
        val = pia1_crb;
        break;

    case PET_PIA2_PA:
        if ((pia2_cra & 0x04u) != 0u) {
            if ((pia2_cra & 0xC0u) != 0u) {
                pia2_cra = (unsigned char)(pia2_cra & 0x3Fu);
                pet_update_irq();
            }
            pia2_pa_in = (unsigned char)(pia2_pb_out & ieee_dev_dio);
            val = (unsigned char)((pia2_pa_in & (unsigned char)(~pia2_ddra)) |
                                  (pia2_pa_out & pia2_ddra));
        } else {
            val = pia2_ddra;
        }
        break;
    case PET_PIA2_CRA:
        val = pia2_cra;
        break;
    case PET_PIA2_PB:
        if ((pia2_crb & 0x04u) != 0u) {
            if ((pia2_crb & 0xC0u) != 0u) {
                pia2_crb = (unsigned char)(pia2_crb & 0x3Fu);
                pet_update_irq();
            }
            val = (unsigned char)((pia2_pb_in & (unsigned char)(~pia2_ddrb)) |
                                  (pia2_pb_out & pia2_ddrb));
        } else {
            val = pia2_ddrb;
        }
        break;
    case PET_PIA2_CRB:
        pia2_crb = (unsigned char)(pia2_crb & 0x7Fu);
        val = pia2_crb;
        break;

    case PET_VIA_DRB:
        if ((via_pcr & 0xA0u) != 0x20u) {
            if ((via_ifr & 0x08u) != 0u) {
                via_ifr = (unsigned char)(via_ifr & 0xF7u);
                if ((via_ier & 0x08u) != 0u) pet_update_irq();
            }
        }
        if ((via_ifr & 0x10u) != 0u) {
            via_ifr = (unsigned char)(via_ifr & 0xEFu);
            if ((via_ier & 0x10u) != 0u) pet_update_irq();
        }
        pet_ieee_poll_talk();
        via_drb_in = (unsigned char)((via_drb_in & 0x3Eu) | 0x10u);
        if ((pet_ieee_dav_out() & ieee_dev_dav) != 0u) {
            via_drb_in = (unsigned char)(via_drb_in | 0x80u);
        }
        if ((pet_ieee_nrfd_out() & ieee_dev_nrfd) != 0u) {
            via_drb_in = (unsigned char)(via_drb_in | 0x40u);
        }
        if ((pet_ieee_ndac_out() & ieee_dev_ndac) != 0u) {
            via_drb_in = (unsigned char)(via_drb_in | 0x01u);
        }
        val = (unsigned char)((via_drb_in & (unsigned char)(~via_ddrb)) |
                              (via_drb_out & via_ddrb));
        break;
    case PET_VIA_DRA:
        if ((via_pcr & 0x0Au) != 0x02u) {
            if ((via_ifr & 0x01u) != 0u) {
                via_ifr = (unsigned char)(via_ifr & 0xFEu);
                if ((via_ier & 0x01u) != 0u) pet_update_irq();
            }
        }
        if ((via_ifr & 0x02u) != 0u) {
            via_ifr = (unsigned char)(via_ifr & 0xFDu);
            if ((via_ier & 0x02u) != 0u) pet_update_irq();
        }
        val = (unsigned char)((via_dra_in & (unsigned char)(~via_ddra)) |
                              (via_dra_out & via_ddra));
        break;
    case PET_VIA_DDRB: val = via_ddrb; break;
    case PET_VIA_DDRA: val = via_ddra; break;
    case PET_VIA_T1CL:
        if ((via_ifr & 0x40u) != 0u) {
            via_ifr = (unsigned char)(via_ifr & 0xBFu);
            if ((via_ier & 0x40u) != 0u) pet_update_irq();
        }
        val = via_t1cl;
        break;
    case PET_VIA_T1CH: val = via_t1ch; break;
    case PET_VIA_T1LL: val = via_t1ll; break;
    case PET_VIA_T1LH: val = via_t1lh; break;
    case PET_VIA_T2CL:
        if ((via_ifr & 0x20u) != 0u) {
            via_ifr = (unsigned char)(via_ifr & 0xDFu);
            if ((via_ier & 0x20u) != 0u) pet_update_irq();
        }
        val = via_t2cl;
        break;
    case PET_VIA_T2CH: val = via_t2ch; break;
    case PET_VIA_SR:
        if ((via_ifr & 0x04u) != 0u) {
            via_ifr = (unsigned char)(via_ifr & 0xFBu);
            if ((via_ier & 0x04u) != 0u) pet_update_irq();
        }
        val = via_sr;
        break;
    case PET_VIA_ACR: val = via_acr; break;
    case PET_VIA_PCR: val = via_pcr; break;
    case PET_VIA_IFR: val = via_ifr; break;
    case PET_VIA_IER: val = via_ier; break;
    case PET_VIA_ANH:
        val = (unsigned char)((via_dra_in & (unsigned char)(~via_ddra)) |
                              (via_dra_out & via_ddra));
        break;
    default:
        val = 0xFFu;
        break;
    }

    return val;
}

static void pet_io_write(unsigned int off, unsigned char d8)
{
    unsigned char old_pcr;

    switch (off) {
    case PET_PIA1_PA:
        if ((pia1_cra & 0x04u) != 0u) {
            pia1_pa_out = d8;
            pet_refresh_keyrow();
        } else {
            pia1_ddra = d8;
        }
        break;
    case PET_PIA1_CRA:
        pia1_cra = (unsigned char)((pia1_cra & 0xC0u) | (d8 & 0x3Fu));
        if (((pia1_cra & 0x38u) == 0x38u) && (pia1_ca2 == 0u)) {
            pia1_ca2 = 1u;
            host_blank = 0u;
            host_trap_pending = 1u;
        } else if (((pia1_cra & 0x38u) == 0x30u) && (pia1_ca2 != 0u)) {
            pia1_ca2 = 0u;
            host_blank = 1u;
            host_trap_pending = 1u;
        }
        break;
    case PET_PIA1_PB:
        if ((pia1_crb & 0x04u) != 0u) pia1_pb_out = d8;
        else pia1_ddrb = d8;
        break;
    case PET_PIA1_CRB:
        pia1_crb = (unsigned char)((pia1_crb & 0xC0u) | (d8 & 0x3Fu));
        break;

    case PET_PIA2_PA:
        if ((pia2_cra & 0x04u) != 0u) pia2_pa_out = d8;
        else pia2_ddra = d8;
        break;
    case PET_PIA2_CRA:
        pia2_cra = (unsigned char)((pia2_cra & 0xC0u) | (d8 & 0x3Fu));
        pet_ieee_update();
        break;
    case PET_PIA2_PB:
        if ((pia2_crb & 0x04u) != 0u) pia2_pb_out = d8;
        else pia2_ddrb = d8;
        break;
    case PET_PIA2_CRB:
        pia2_crb = (unsigned char)((pia2_crb & 0xC0u) | (d8 & 0x3Fu));
        pet_ieee_update();
        break;

    case PET_VIA_DRB:
        if ((via_pcr & 0xA0u) != 0x20u) {
            if ((via_ifr & 0x08u) != 0u) {
                via_ifr = (unsigned char)(via_ifr & 0xF7u);
                if ((via_ier & 0x08u) != 0u) pet_update_irq();
            }
        }
        if ((via_ifr & 0x10u) != 0u) {
            via_ifr = (unsigned char)(via_ifr & 0xEFu);
            if ((via_ier & 0x10u) != 0u) pet_update_irq();
        }
        via_drb_out = d8;
        pet_ieee_update();
        break;
    case PET_VIA_DRA:
        if ((via_pcr & 0x0Au) != 0x02u) {
            if ((via_ifr & 0x01u) != 0u) {
                via_ifr = (unsigned char)(via_ifr & 0xFEu);
                if ((via_ier & 0x01u) != 0u) pet_update_irq();
            }
        }
        if ((via_ifr & 0x02u) != 0u) {
            via_ifr = (unsigned char)(via_ifr & 0xFDu);
            if ((via_ier & 0x02u) != 0u) pet_update_irq();
        }
        via_dra_out = d8;
        break;
    case PET_VIA_DDRB: via_ddrb = d8; break;
    case PET_VIA_DDRA: via_ddra = d8; break;
    case PET_VIA_T1CL: via_t1ll = d8; break;
    case PET_VIA_T1CH:
        if ((via_ifr & 0x40u) != 0u) {
            via_ifr = (unsigned char)(via_ifr & 0xBFu);
            if ((via_ier & 0x40u) != 0u) pet_update_irq();
        }
        via_t1lh = d8;
        via_t1ch = d8;
        via_t1_1shot = 1u;
        via_t1cl = via_t1ll;
        break;
    case PET_VIA_T1LL: via_t1ll = d8; break;
    case PET_VIA_T1LH:
        if ((via_ifr & 0x40u) != 0u) {
            via_ifr = (unsigned char)(via_ifr & 0xBFu);
            if ((via_ier & 0x40u) != 0u) pet_update_irq();
        }
        via_t1lh = d8;
        break;
    case PET_VIA_T2CL:
        via_t2ll = d8;
        pet_cb2_sync(0u);
        break;
    case PET_VIA_T2CH:
        if ((via_ifr & 0x20u) != 0u) {
            via_ifr = (unsigned char)(via_ifr & 0xDFu);
            if ((via_ier & 0x20u) != 0u) pet_update_irq();
        }
        if ((via_acr & 0x20u) == 0u) via_t2_1shot = 1u;
        via_t2cl = via_t2ll;
        via_t2ch = d8;
        break;
    case PET_VIA_SR:
        if ((via_ifr & 0x04u) != 0u) {
            via_ifr = (unsigned char)(via_ifr & 0xFBu);
            if ((via_ier & 0x04u) != 0u) pet_update_irq();
        }
        via_sr = d8;
        pet_cb2_sync(1u);
        break;
    case PET_VIA_ACR:
        via_acr = d8;
        pet_cb2_sync(1u);
        break;
    case PET_VIA_PCR:
        old_pcr = via_pcr;
        via_pcr = d8;
        if (((old_pcr & 0x0Cu) == 0x0Cu) && ((d8 & 0x0Cu) == 0x0Cu) &&
            (((old_pcr ^ d8) & 0x02u) != 0u)) {
            host_charset = ((d8 & 0x02u) != 0u) ? 2u : 1u;
            host_trap_pending = 1u;
        }
        if (((old_pcr ^ d8) & 0xE0u) != 0u) {
            pet_cb2_sync(0u);
        }
        break;
    case PET_VIA_IFR:
        via_ifr = (unsigned char)(via_ifr & (unsigned char)(~(d8 & 0x7Fu)));
        pet_update_irq();
        break;
    case PET_VIA_IER:
        if ((d8 & 0x80u) != 0u) via_ier = (unsigned char)(via_ier | d8);
        else via_ier = (unsigned char)(via_ier & (unsigned char)(~d8));
        pet_update_irq();
        break;
    case PET_VIA_ANH:
        via_dra_out = d8;
        break;
    default:
        break;
    }
}

static void pet_io_reset(void)
{
    int i;
    for (i = 0; i < 10; i++) host_keyrows[i] = 0xFFu;
    host_charset = 1u;
    host_blank = 0u;

    pia1_pa_in = 0xF0u; pia1_pa_out = 0u; pia1_ddra = 0u; pia1_cra = 0u;
    pia1_pb_in = 0xFFu; pia1_pb_out = 0u; pia1_ddrb = 0u; pia1_crb = 0u;
    pia1_ca2 = 0u; pia1_cb1 = 0u;

    pia2_pa_in = 0xFFu; pia2_pa_out = 0u; pia2_ddra = 0u; pia2_cra = 0u;
    pia2_pb_in = 0xFFu; pia2_pb_out = 0u; pia2_ddrb = 0u; pia2_crb = 0u;

    via_drb_in = 0xC1u; via_drb_out = 0x06u; via_dra_in = 0xFFu; via_dra_out = 0u;
    via_ddrb = 0u; via_ddra = 0u;
    via_t1cl = 0xFFu; via_t1ch = 0xFFu; via_t1_1shot = 0u; via_t1ll = 0xFFu; via_t1lh = 0xFFu;
    via_t2cl = 0xFFu; via_t2ch = 0xFFu; via_t2_1shot = 0u; via_t2ll = 0xFFu;
    via_sr = 0u; via_acr = 0u; via_pcr = 0u; via_ifr = 0u; via_ier = 0x80u;

    pia2_pb_out = 0xFFu;
    video_cycle = 0u;
    last_cycle = io_mbox.cycle;
    irq_signal = 0u;
    host_trap_pending = 0u;
    pet_ieee_reset();
    cb2_mode_last = 0u;
    cb2_sr_last = 0u;
    cb2_per_last = 0u;
    cb2_lvl_last = 0;
    pet_cb2_emit_edge(0, 1u);
    io_mbox.ctl = 0u;
    io_mbox.next_event_cycle = io_mbox.cycle + PET_VBLANK_FALL_CYCLE;
    if (io_mbox.next_event_cycle == 0u) io_mbox.next_event_cycle = 1u;
}

static void pet_io_dispatch(void)
{
    unsigned int elapsed = io_mbox.cycle - last_cycle;
    unsigned int next_cyc;
    unsigned int ctl;

    last_cycle = io_mbox.cycle;
    if (elapsed != 0u) {
        pet_advance(elapsed);
    }

    if (io_mbox.op == 0u) {
        io_mbox.value = (unsigned int)pet_io_read(io_mbox.addr - PET_IO_BASE);
    } else if (io_mbox.op == 1u) {
        pet_io_write(io_mbox.addr - PET_IO_BASE, (unsigned char)(io_mbox.value & 0xFFu));
    }

    ctl = (unsigned int)irq_signal;
    if ((host_trap_pending != 0u) || (ieee_trap_pending != 0u)) {
        unsigned int state_byte = (((unsigned int)host_blank & 1u) << 4) |
                                  ((unsigned int)host_charset & 0x0Fu) |
                                  ((ieee_trap_pending != 0u) ? 0x80u : 0u);
        ctl |= 4u | (state_byte << 8);
        host_trap_pending = 0u;
        ieee_trap_pending = 0u;
    }
    io_mbox.ctl = ctl;
    next_cyc = io_mbox.cycle + pet_cycles_to_event();
    io_mbox.next_event_cycle = (next_cyc == 0u) ? 1u : next_cyc;
}

int main(void)
{
    for (;;) {
        if (io_mbox.op == 3u) {
            pet_io_reset();
        } else {
            pet_io_dispatch();
        }
        __yield();
    }
    return 0;
}
