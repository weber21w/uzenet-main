"""Decode numeric NFR1 retained records (UNDIAG pages4,8,9,10)."""
def signed(value,bits=32):
    value&=(1<<bits)-1
    return value-(1<<bits) if value&(1<<(bits-1)) else value

def decode(words):
    if len(words)!=24 or words[0]!=0x4e465231:raise ValueError('Invalid NFR1 record')
    result=dict(format='NFR1',source_build=f'{words[1]:08x}')
    if words[2]&1:
        p=words[3:10]
        result['wifi']=dict(boot=p[0],uptime_ms=p[1],reason=p[2],disconnects=p[3],connections=p[4],
                            was_associated=bool(p[5]&1),last_connect_ms=p[6])
    if words[2]&2:
        p=words[10:17];op=p[5]>>24
        result['io']=dict(boot=p[0],snapshot_ms=p[1],last_receive_ms=p[2],last_transmit_ms=p[3],
                          failure_observed=bool(op),peer_eof=bool(op in (1,3) and not signed(p[5],24)),
                          poll_timeout=bool(op==6 and not signed(p[5],24)),
                          failure_ms=p[4],operation={0:'none',1:'TCP read',2:'TCP write',3:'TLS read',4:'TLS write',5:'TLS read poll',6:'TLS write poll'}.get(op,str(op)),
                          result=signed(p[5],24),system_errno=signed(p[6]),
                          receive_age_ms=(p[1]-p[2])&0xffffffff,transmit_age_ms=(p[1]-p[3])&0xffffffff)
    if words[2]&2 and (words[15]>>24)==7:
        result['io'].update(operation='heap allocation failure',system_errno=None,
                            allocation_caller=f'0x{0x40000000+(words[15]&0xffffff):08x}',requested_bytes=words[16])
    if words[2]&4:
        p=words[17:24]
        result['tls']=dict(boot=p[0],uptime_ms=p[1],result=signed(p[2]),esp_error=signed(p[3]),
                           tls_error=signed(p[4]),certificate_flags=p[5],connection_state=signed(p[6],16),
                           handshake_state=signed(p[6]>>16,16))
    if words[2]&8:
        p=words[17:24]
        result['tls_buffer']=dict(boot=p[0],uptime_ms=p[1],site=p[2],
                                 operation={1:'TX growth',2:'TX idle shrink'}.get(p[2],'unknown'),
                                 recovered=p[2]==2,requested_bytes=p[3],free_heap8=p[4],
                                 free_heap32=p[5],minimum_heap32=p[6])
    if words[2]&16:
        p=words[17:24]
        result['tcp_reset']=dict(boot=p[0],uptime_ms=p[1],caller=f'0x{p[2]:08x}',
                                 state=p[3],sequence=p[4],ack=p[5],
                                 remote_port=p[6]>>16,via_tcp_abort=bool(p[6]&1))
    return result


def decode_close(words):
    if len(words)!=12 or words[0]!=0x4e434c31:raise ValueError('Invalid NCL1 record')
    op=words[10]>>24
    result=dict(format='NCL1',source_build=f'{words[1]:08x}',boot=words[2],uptime_ms=words[3],
                operation={1:'TLS delete',2:'socket close',3:'socket shutdown'}.get((words[4]>>16)&15,'unknown'),
                wifi_last_event_associated=bool(words[4]&(1<<28)),
                wifi_event_seen_this_boot=bool(words[4]&(1<<29)),
                wifi_disconnect_reason_this_boot=(words[4]>>20)&255,
                socket=words[4]&0xffff,callers=[f'0x{v:08x}' if v else None for v in words[5:8]],
                state=words[8],last_io_failure_ms=words[9],
                last_io_operation={0:'none',1:'TCP read',2:'TCP write',3:'TLS read',4:'TLS write',5:'TLS read poll',6:'TLS write poll'}.get(op,str(op)),
                last_io_result=signed(words[10],24),last_io_errno=signed(words[11]))
    if result['operation']=='TLS delete':
        result.update(connection_state=signed(words[8],16),handshake_state=signed(words[8]>>16,16))
    if op==7:
        result.update(last_io_operation='heap allocation failure',last_io_errno=None,
                      allocation_caller=f'0x{0x40000000+(words[10]&0xffffff):08x}',requested_bytes=words[11])
    return result
