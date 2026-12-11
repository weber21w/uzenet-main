#!/usr/bin/env python3
"""Qualify a fresh Radio SSL application exchange from fixed-bench UART wires."""
import importlib.util
import numpy as np


def analyze(path,rate,samples,hardware_root,fault_meta=None):
    spec=importlib.util.spec_from_file_location('radio_at_decode',hardware_root/'at-probe/analyze.py')
    decoder=importlib.util.module_from_spec(spec);spec.loader.exec_module(decoder)
    raw=np.fromfile(path,dtype=np.uint8)
    if len(raw)!=samples:raise ValueError(f'Incomplete analyzer acquisition: {len(raw)} / {samples}')
    result={'passed':False,'sample_rate':rate,'samples':len(raw),'duration_s':len(raw)/rate,'bauds':{}}
    identify=b'\x20UZRADIO1\x26\x00\x00\x35\x00'
    hello=b'\xf1\x0cHello 5 1FFF'
    capabilities=b'\xf1\x08V\x05\x05\x50\xff\x1f\x01\x07'
    markers=[]
    for baud in (9600,115200):
        streams=[];errors=[]
        for bit in (0,1):
            frames,faults=decoder.frames((raw&(1<<bit))!=0,rate,baud,error_times=True,center_edges=True)
            streams.append(frames);errors.append(faults)
        tx,rx=streams;txbytes=bytes(f['byte'] for f in tx);rxbytes=bytes(f['byte'] for f in rx)
        if fault_meta is not None:
            phase=fault_meta['reset_phase'];hold=fault_meta['reset_hold_frames']
            expected=bytes([0xe7,ord('R'),ord('F'),phase,hold&255,hold>>8,0xa5^phase^(hold&255)^(hold>>8)])
            for i in range(len(txbytes)):
                if txbytes[i:i+7]==expected:markers.append({'baud':baud,'start_s':tx[i]['start_s'],'end_s':tx[i+6]['end_s']})
        matches=[]
        for i in range(len(txbytes)):
            if txbytes[i:i+len(identify)]!=identify:continue
            id_end=tx[i+len(identify)-1]['end_s']
            j=txbytes.find(hello,i+len(identify))
            if j<0:continue
            hello_start=tx[j]['start_s'];hello_end=tx[j+len(hello)-1]['end_s']
            next_id=txbytes.find(identify,i+len(identify))
            # Never join an abandoned login to a later retry's Hello/reply.
            # Both application reply budgets are 15 seconds in the ROM.
            if (next_id>=0 and next_id<j) or hello_start-id_end>16:continue
            # A whole RSVP response must lie after identification and before
            # Hello, followed by the complete expected capability frame.
            replies=[k for k,f in enumerate(rx) if f['byte']==0x36 and f['start_s']>=id_end and k+9<len(rx) and rx[k+9]['end_s']<=hello_start]
            for k in range(len(rxbytes)):
                if (rxbytes[k:k+len(capabilities)]==capabilities and
                    hello_end<=rx[k]['start_s']<=hello_end+16 and replies and
                    (next_id<0 or rx[k+len(capabilities)-1]['end_s']<tx[next_id]['start_s'])):
                    lo,hi=tx[i]['start_s'],rx[k+len(capabilities)-1]['end_s']
                    faults=[sum(lo<=t<=hi for t in group) for group in errors]
                    matches.append({'identify_start_s':lo,'capabilities_end_s':hi,'framing_errors':faults,'passed':not any(faults)})
        result['bauds'][str(baud)]={'tx_bytes':len(tx),'rx_bytes':len(rx),'rom_identifies':txbytes.count(identify),'hello_commands':txbytes.count(hello),'explicit_tls_connect_commands':txbytes.count(b'AT+CIPSTART=\"SSL\",\"uzenet.us\",34567\r\n'),'saved_profile_write_commands':txbytes.count(b'AT+SAVETRANSLINK='),'capability_frames':rxbytes.count(capabilities),'observed_capability_payloads':sorted({rxbytes[k+2:k+10].hex() for k in range(len(rxbytes)-9) if rxbytes[k:k+3]==b'\xf1\x08V'}),'qualified_exchanges':matches}
        if any(x['passed'] for x in matches):result['passed']=True
    if fault_meta is not None:
        result['reset_markers']=markers
        for values in result['bauds'].values():
            for exchange in values['qualified_exchanges']:
                exchange['after_injected_reset']=len(markers)==1 and exchange['identify_start_s']>=markers[0]['start_s']+max(0,fault_meta['reset_hold_frames']/60.05444174146464-.1)
                exchange['passed']=exchange['passed'] and exchange['after_injected_reset']
        result['passed']=len(markers)==1 and any(x['passed'] for values in result['bauds'].values() for x in values['qualified_exchanges'])
    result['note']='Requires ordered ROM identify, complete RSVP, Hello and exact capabilities on both captured UART wires. Does not establish analog audio quality or independently observe PD3 reset.'
    return result
