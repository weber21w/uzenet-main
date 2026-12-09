"""Decode STR1 retained transparent-stream summaries (UNDIAG pages1..3)."""
def decode(words):
    if len(words)!=18 or words[0]!=0x53545231:raise ValueError('Invalid STR1 summary')
    rssi=words[15]&255
    if rssi&128:rssi-=256
    return dict(format='STR1',source_build=f'{words[1]:08x}',boot=words[2],stream_ms=words[3],
                sampled_heap=dict(min_free8=words[4],min_largest8=words[5],min_free32=words[6],min_largest32=words[7]),
                uart=dict(max_write_bytes=words[8],max_write_ms=words[9],tx_bytes=words[10],
                          rx_fifo_overflows=words[13]&255,rx_buffer_full=(words[13]>>8)&255,
                          framing=(words[13]>>16)&255,parity=words[13]>>24,
                          sampled_max_rx_pending=words[16],sampled_min_tx_item_space=None if words[17]==0xffffffff else words[17]),
                tls=dict(rx_bytes=words[11],rx_calls=words[12]),
                sampler=dict(max_gap_ms=words[14]&65535,max_heap_probe_us=words[14]>>16),
                wifi=dict(last_rssi_dbm=rssi,last_channel=(words[15]>>8)&255,ap_tag=f'{words[15]>>16:04x}'))
