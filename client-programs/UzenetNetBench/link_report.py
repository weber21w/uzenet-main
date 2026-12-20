"""Receive and decode the ESP link records the AVR sends after a TCP run."""
import argparse,json,re,socket,struct,threading,time
from pathlib import Path
# From un_stream_record.h and un_failure_record.h
STREAM_MAGIC=0x53545231
FAILURE_MAGIC=0x4e465231
FAILURE_WIFI=3
REASONS={1:'unspecified',2:'authentication expired',3:'AP left (deauthenticated us)',4:'AP dropped us as inactive',5:'AP full',6:'not authenticated',
    7:'not associated',8:'association left',14:'MIC failure',15:'4-way handshake timeout',16:'group key update timeout',
    200:'beacon timeout (ESP stopped hearing the AP)',201:'AP not found',202:'authentication failed',203:'association failed',
    204:'handshake timeout',205:'connection failed',206:'AP clock reset'}
def reason(n):return f'{n} {REASONS.get(n,"see esp_wifi_types.h")}'
BEACON_MAGIC=0x5542 # pages 5/6 of a --beacon-trace ESP build
def beacon_trace(pages):
    """Router beacon and receive-pool counters, or None for other builds."""
    if 5 not in pages or 6 not in pages or pages[5][0]>>16!=BEACON_MAGIC:return None
    a,b=pages[5],pages[6];interval=a[0]&0xffff
    expected=round(a[5]/(interval*1.024))if interval else None
    return dict(connected_ms=a[5],beacon_interval_tu=interval,beacons_expected=expected,
        beacons_at_interrupt=a[1],beacons_at_station=a[2],probe_replies_at_interrupt=a[3]&0xffff,
        probe_replies_at_station=a[3]>>16,probes_sent=a[4],receive_pool_failures=b[0],receive_pool_allocations=b[1],
        longest_station_silence_ms=b[2],drop_silence_at_interrupt_ms=b[3],drop_silence_at_station_ms=b[4],
        drop_silence_frames=b[5]&0xffff,drop_silence_pool_failures=b[5]>>16,
        **(sibling(pages[7])if 7 in pages else{}))
def sibling(c):
    ids=[(w>>8*i)&255 for w in c[4:6]for i in range(4)]
    return dict(sibling_beacons=c[0],data_frames_from_router=c[1],timer_resets_from_data=c[2],timer_resets_from_sibling=c[3],
        sibling_element_ids=[i for i in ids if i!=255])
def decode(text):
    head=re.match(r'UZND status=(\d+) pages=(\d+)\n',text)
    if not head:raise ValueError('Not a link report')
    pages={int(n):struct.unpack('<6I',bytes.fromhex(h))for n,h in re.findall(r'^(\d\d) ([0-9a-f]{48})$',text,re.M)}
    if len(pages)!=int(head[2]):raise ValueError('Truncated link report')
    out=dict(status=int(head[1]),pages={k:['%08x'%x for x in v]for k,v in sorted(pages.items())})
    if 0 in pages:
        p=pages[0];out['firmware']=dict(build='%08x'%p[0],reset_reason=p[1],boots=p[2],uptime_ms=p[5])
    # A retained stream record replaces pages 1-3; page 1 then starts with its magic.
    if 3 in pages and not(1 in pages and pages[1][0]==STREAM_MAGIC):
        p=pages[3];rssi=p[0]&255
        out['link']=dict(rssi_dbm=rssi-256 if rssi>127 else rssi,channel=p[0]>>8&255,power_save=p[0]>>16&255,
            disconnects=p[1],connections=p[2],last_reason=reason(p[3])if p[1]else None,heap_free=p[4],heap_min=p[5])
    if all(n in pages for n in(4,8,9,10)):
        f=[x for n in(4,8,9,10)for x in pages[n]]
        if f[0]==FAILURE_MAGIC and f[2]&1:
            q=f[FAILURE_WIFI:FAILURE_WIFI+7]
            out['previous_drop']=dict(build='%08x'%f[1],boot=q[0],at_ms=q[1],reason=reason(q[2]),was_connected=bool(q[5]),connected_at_ms=q[6])
    beacons=beacon_trace(pages)
    if beacons:out['beacons']=beacons
    out['text']=[l for l in text.split('\n')if l.startswith(('+CWJAP','+SYSRAM','+SLEEP'))]
    return out
def collect(bind,port,timeout):
    found=[];done=threading.Event()
    def handle(s):
        data=b''
        with s:
            s.settimeout(15)
            try:
                while part:=s.recv(4096):data+=part
            except OSError:pass
        if data.startswith(b'UZND'):found.append(data.decode('ascii','replace'));done.set()
    with socket.create_server((bind,port))as l:
        l.settimeout(.5);end=time.monotonic()+timeout
        while not done.is_set()and time.monotonic()<end:
            try:s,_=l.accept()
            except TimeoutError:continue
            threading.Thread(target=handle,args=(s,),daemon=True).start()
    return found[0]if found else None
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--bind',required=True);p.add_argument('--port',type=int,default=18081)
    p.add_argument('--timeout',type=float,default=180);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
    text=collect(a.bind,a.port,a.timeout)
    if text is None:raise SystemExit('No link report received')
    a.output.with_suffix('.txt').write_text(text);report=decode(text);a.output.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items()if k!='pages'}))
