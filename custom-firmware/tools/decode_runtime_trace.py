"""Decode numeric, reset-retained Radio UART snapshots from the bench JSON."""
import argparse
import json
from pathlib import Path

KINDS = ('write', 'wait', 'read', 'available', 'notify', 'worker')
STAGES = {
    'write': ('idle', 'owner/RX lock', 'bridge locked', 'stock UART write', 'reacquiring bridge'),
    'wait': ('idle', 'bridge lock', 'bridge locked', 'stock UART drain'),
    'read': ('idle', 'RX lock', 'bridge locked', 'stock UART read'),
    'available': ('idle', 'RX lock', 'bridge locked', 'stock UART length'),
    'notify': ('idle', 'RX lock', 'bridge locked', 'AT receive notification'),
    'worker': ('idle', 'entry/RX lock', 'TX lock', 'UART service', 'boot service', 'network poll', 'AT notification'),
}


def decode(words):
    if (len(words),words[0] if words else 0) not in ((18,0x52544331),(24,0x52544332)):
        raise ValueError('Expected RTC1/18 or RTC2/24 numeric words')
    callbacks = {}
    for i, name in enumerate(KINDS):
        stage = (words[6] >> (4*i)) & 15
        age = (words[11] >> (6*i)) & (3 if i == 5 else 63)
        callbacks[name] = dict(stage=STAGES[name][stage] if stage < len(STAGES[name]) else stage,
                               age_at_least_ms=age*(250 if i == 5 else 50))
    result = dict(build=f'{words[1]:08x}', boots=words[2], uptime_ms=words[3],
                wifi_disconnects=words[4], wifi_reason=words[5], callbacks=callbacks,
                uart=dict(rx_fifo=words[7]&255, tx_fifo=(words[7]>>16)&255,
                          conf1=f'{words[8]:08x}', interrupts_enabled=f'{words[9]:08x}',
                          interrupts_raw=f'{words[10]:08x}', tx_empty_enabled=bool(words[9]&2),
                          rx_full_enabled=bool(words[9]&1), rx_timeout_enabled=bool(words[9]&256),
                          rx_overflow_pending=bool(words[10]&16)),
                counts=dict(zip(('write_calls','write_bytes','read_calls','read_bytes','notify_calls','notify_bytes'),words[12:18])))

    if len(words)==24:
        result.update(heap=dict(free_bytes=words[18],boot_min_free_bytes=words[19],stream_min_free_bytes=words[20]),
                      wifi_last_disconnect_ms=words[21],wifi_last_connect_ms=words[22],
                      max_trace_interval_ms=words[23])
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('input', type=Path)
    args = parser.parse_args()
    result = json.loads(args.input.read_text())
    print(json.dumps([dict(time_s=s['time_s'], **decode(s['words'])) for s in result['snapshots']], indent=2))
