#!/usr/bin/env python3
"""Verify runtime lwIP TCP_WND override against the real patched lwIP stack."""
import argparse
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]

HARNESS = r'''
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include "lwip/init.h"
#include "lwip/tcp.h"
#include "lwip/priv/tcp_priv.h"

static u16_t g_wnd = 0u;
u16_t un_lwip_tcp_wnd_override(void) { return g_wnd; }

int main(void) {
    lwip_init();

    /* 1. Override == 0 -> exact compile-time TCP_WND preserved */
    g_wnd = 0u;
    struct tcp_pcb *p0 = tcp_new();
    assert(p0 != NULL);
    assert(p0->rcv_wnd == TCP_WND);
    assert(p0->rcv_ann_wnd == TCP_WND);
    tcp_abort(p0);

    /* 2. HEAP_SAVER (2880 B = 2 MSS) */
    g_wnd = 2880u;
    struct tcp_pcb *p1 = tcp_new();
    assert(p1 != NULL);
    assert(p1->rcv_wnd == 2880u);
    assert(p1->rcv_ann_wnd == 2880u);

    /* 3. Mid-connection grow to FAST_DL (7200 B = 5 MSS) via tcp_recved */
    g_wnd = 7200u;
    p1->state = ESTABLISHED;
    p1->rcv_nxt = 1440u;
    p1->rcv_ann_right_edge = 2880u;
    p1->rcv_wnd = 1440u; /* 1440 B unread out of 2880 cap */
    tcp_recved(p1, 1440u);
    assert(p1->rcv_wnd == 7200u);
    assert(p1->rcv_ann_wnd == 7200u);

    /* 4. Mid-connection shrink back to HEAP_SAVER (2880 B): RFC-safe right-edge drain */
    g_wnd = 2880u;
    p1->rcv_nxt = 2880u;
    p1->rcv_ann_right_edge = 1440u + 7200u; /* 8640; owed = 5760 */
    p1->rcv_wnd = 5760u; /* 1440 B unread out of 7200 cap */
    tcp_recved(p1, 1440u);
    assert(p1->rcv_wnd == 5760u); /* honors previously advertised 5760 without drop! */
    /* Peer sends 2880 B draining owed to 2880 -> now capped at 2880 */
    p1->rcv_nxt = 5760u;
    p1->rcv_wnd = 2880u; /* 2880 B unread out of 5760 cap */
    tcp_recved(p1, 2880u);
    assert(p1->rcv_wnd == 2880u);
    /* Raise global cap to 7200 before close -> PCB cap is still 2880 == rcv_wnd (no false RST!) */
    extern u16_t un_lwip_pcb_wnd_cap(const struct tcp_pcb *pcb);
    g_wnd = 7200u;
    assert(un_lwip_pcb_wnd_cap(p1) == 2880u);
    assert(p1->rcv_wnd == un_lwip_pcb_wnd_cap(p1));
    tcp_abort(p1);

    /* 5. Lower & upper safety clamps ([TCP_MSS, 8640]) */
    g_wnd = 100u;
    struct tcp_pcb *p2 = tcp_new();
    assert(p2 != NULL && p2->rcv_wnd == TCP_MSS);
    tcp_abort(p2);

    g_wnd = 65000u;
    struct tcp_pcb *p3 = tcp_new();
    assert(p3 != NULL && p3->rcv_wnd == 8640u);
    tcp_abort(p3);

    puts("PASS: real lwIP dynamic TCP_WND override (default, HEAP_SAVER 2880, FAST_DL 7200, mid-conn grow/shrink, [MSS..8640] clamp)");
    return 0;
}
'''


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('checkout', type=Path)
    args = ap.parse_args()
    src = args.checkout.resolve() / 'esp-idf/components/lwip/lwip/src'
    fixture = ROOT / 'tests/lwip_recovery'
    assert (src / 'core/tcp.c').is_file()
    with tempfile.TemporaryDirectory(prefix='un-tcp-wnd-') as folder:
        f = Path(folder)
        h = f / 'test_wnd.c'
        h.write_text(HARNESS)
        exe = f / 'test_wnd'
        cmd = [
            'cc', '-std=c99', '-O2',
            '-I' + str(fixture), '-I' + str(src / 'include'),
            str(h),
            *[str(p) for p in sorted((src / 'core').glob('*.c'))],
            *[str(p) for p in sorted((src / 'core/ipv4').glob('*.c'))],
            '-o', str(exe),
        ]
        subprocess.run(cmd, check=True)
        subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    main()
