"""Verify un_uart0_fast.h ABI layout and clean Xtensa assembly of un_uart0_fast.S."""
import pathlib, shutil, subprocess, tempfile

ROOT = pathlib.Path(__file__).resolve().parents[1]

WRAPPED_SYMBOLS = (
    '_xt_isr_attach',
    'uart_driver_install',
    'uart_intr_config',
    'uart_set_baudrate',
    'uart_read_bytes',
    'uart_get_buffered_data_len',
    'uart_flush_input',
    'uart_flush',
    'uart_write_bytes',
    'uart_tx_chars',
    'uart_wait_tx_done',
    'un_uart_tx_headroom',
    'esp_at_device_ops_regist',
    'esp_at_custom_ops_regist',
    'at_transparent_transmit_preprocess',
    'at_transparent_transmit',
    'vPortETSIntrLock',
    'vPortETSIntrUnlock',
    'phy_wakeup_rf',
    'lmac_check_ac',
    'wdev_hw_mac_reset',
)

ABI_TEST_C = r'''
#include <stddef.h>
#include <stdint.h>
#include "un_uart0_fast.h"
#define CHK(f, off) typedef char chk_##f[(offsetof(un_uart0_fast_stats_t, f) == (off)) ? 1 : -1]
CHK(magic, 0);
CHK(rx_bytes, 4);
CHK(rx_ring_max, 8);
CHK(rx_ring_drops, 12);
CHK(hw_rxfifo_max, 16);
CHK(hw_ovf_cnt, 20);
CHK(hw_ferr_cnt, 24);
CHK(rx_isr_cnt, 28);
CHK(tx_isr_cnt, 32);
CHK(phy_lock_cnt, 36);
CHK(phy_preempt_cnt, 40);
CHK(last_clkdiv, 44);
typedef char chk_size[(sizeof(un_uart0_fast_stats_t) == 48) ? 1 : -1];
int main(void) { return 0; }
'''

def main():
    with tempfile.TemporaryDirectory() as td:
        td_p = pathlib.Path(td)
        # 1. Host C header ABI offset verification
        c_file = td_p / 'abi.c'
        c_file.write_text(ABI_TEST_C)
        subprocess.check_call([
            'cc', '-std=c99', '-Os', '-Wall', '-Wextra', '-Werror',
            '-I', str(ROOT / 'include'), str(c_file), '-o', str(td_p / 'abi')
        ])
        subprocess.check_call([str(td_p / 'abi')])

        # 2. Verify apply_overlay.py registers all 21 wrapped symbols
        overlay_txt = (ROOT / 'tools/apply_overlay.py').read_text()
        for sym in WRAPPED_SYMBOLS:
            assert f"'{sym}'" in overlay_txt or f'"{sym}"' in overlay_txt, f'Missing wrap in apply_overlay.py: {sym}'

        # 3. Cross-assemble un_uart0_fast.S if xtensa-lx106-elf-gcc is available
        xgcc = shutil.which('xtensa-lx106-elf-gcc') or str(pathlib.Path.home() / 'esp/xtensa-lx106-elf/bin/xtensa-lx106-elf-gcc')
        xnm = shutil.which('xtensa-lx106-elf-nm') or str(pathlib.Path.home() / 'esp/xtensa-lx106-elf/bin/xtensa-lx106-elf-nm')
        xsize = shutil.which('xtensa-lx106-elf-size') or str(pathlib.Path.home() / 'esp/xtensa-lx106-elf/bin/xtensa-lx106-elf-size')
        if pathlib.Path(xgcc).is_file():
            obj = td_p / 'un_uart0_fast.o'
            subprocess.check_call([
                xgcc, '-Wa,--text-section-literals', '-Wa,--longcalls',
                '-ffunction-sections', '-fdata-sections',
                '-c', str(ROOT / 'firmware/un_uart0_fast.S'), '-o', str(obj)
            ])
            nm_out = subprocess.check_output([xnm, str(obj)], text=True)
            defined = {parts[2]: parts[1] for line in nm_out.splitlines() if len(parts := line.split()) == 3}
            for sym in WRAPPED_SYMBOLS:
                wsym = '__wrap_' + sym
                assert defined.get(wsym) == 'T', f'Missing global text symbol {wsym}'
            assert defined.get('un_uart0_fast_set_owned') == 'T', 'Missing global text symbol un_uart0_fast_set_owned'
            assert defined.get('un_uart0_fast_last_rx_us') == 'T', 'Missing global text symbol un_uart0_fast_last_rx_us'
            assert defined.get('un_uart0_fast_set_wake_task') == 'T', 'Missing global text symbol un_uart0_fast_set_wake_task'
            for bsym in ('un_uart0_fast_stats', 'un_uart0_fast_state', 'un_uart0_rx_ring', 'un_uart0_tx_ring'):
                assert defined.get(bsym) == 'B', f'Missing global BSS symbol {bsym}'
            sec_out = subprocess.check_output([xsize, '-A', str(obj)], text=True)
            iram = sum(int(p[1]) for l in sec_out.splitlines() if len(p := l.split()) == 3 and p[0].startswith('.iram1.text'))
            flash = sum(int(p[1]) for l in sec_out.splitlines() if len(p := l.split()) == 3 and p[0].startswith('.text.'))
            bss = sum(int(p[1]) for l in sec_out.splitlines() if len(p := l.split()) == 3 and p[0].startswith('.bss.'))
            print(f'PASS: un_uart0_fast.S ABI + Xtensa assembly ({len(WRAPPED_SYMBOLS)} wraps, IRAM={iram} B, Flash={flash} B, BSS={bss} B)')
        else:
            print(f'PASS: un_uart0_fast.h ABI + overlay wrap check ({len(WRAPPED_SYMBOLS)} wraps; xtensa-lx106-elf-gcc not installed)')

if __name__ == '__main__':
    main()
