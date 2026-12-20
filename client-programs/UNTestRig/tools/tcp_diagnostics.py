"""Read-only Linux TCP_INFO decoding, with optional fields bounded by ABI size."""
import struct


def linux_tcp_info(data):
    # Fixed prefix from linux/tcp.h. Newer kernels append fields; older ones
    # return fewer bytes. Never turn an absent trailing counter into zero.
    if len(data) < 104:
        raise ValueError('TCP_INFO is shorter than its fixed Linux prefix')
    fields = {
        'rto_us': (8, 'I'), 'send_mss_bytes': (16, 'I'),
        'unacked_segments': (24, 'I'), 'lost_segments': (32, 'I'),
        'retransmitted_unacked_segments': (36, 'I'), 'rtt_us': (68, 'I'),
        'rtt_variation_us': (72, 'I'), 'congestion_window_segments': (80, 'I'),
        'total_retransmissions': (100, 'I'), 'pacing_bytes_per_second': (104, 'Q'),
        'bytes_acked': (120, 'Q'), 'bytes_received': (128, 'Q'),
        'segments_out': (136, 'I'), 'segments_in': (140, 'I'),
        'not_sent_bytes': (144, 'I'), 'min_rtt_us': (148, 'I'),
        'delivery_bytes_per_second': (160, 'Q'), 'busy_us': (168, 'Q'),
        'recv_window_limited_us': (176, 'Q'), 'send_buffer_limited_us': (184, 'Q'),
        'bytes_sent': (200, 'Q'), 'retransmitted_bytes': (208, 'Q'),
        'send_window_bytes': (228, 'I'),
    }
    result = dict(platform='linux', returned_bytes=len(data), state=data[0],
                  congestion_state=data[1], retransmit_backoff=data[4])
    for name, (offset, kind) in fields.items():
        if len(data) >= offset + struct.calcsize('=' + kind):
            result[name] = struct.unpack_from('=' + kind, data, offset)[0]
    return result
