#!/usr/bin/env python3
"""Decode retained ESP reports from Radio's numeric firmware-*.jsonl logs."""
import argparse,json,sys
from pathlib import Path
from decode_runtime_trace import decode
from decode_failure_record import decode as decode_failure,decode_close
from decode_stream_record import decode as decode_stream

def reports(rows,uid=None):
    pages={}
    for row in rows:
        user=row['uid'];page=row['page'];words=row['words']
        if uid is not None and user!=uid:continue
        if not 0<=page<=10:continue # Radio's separate audio timing page11.
        if len(words)!=6:raise ValueError('Invalid numeric debug page')
        if page==0:pages[user]={}
        group=pages.setdefault(user,{})
        group[page]=words
        if page==3 and all(p in group for p in (1,2,3)) and group[1][0]==0x53545231:
            summary=dict(uid=user,received_unix=row['time'],**decode_stream(group[1]+group[2]+group[3]))
            if 0 in group:
                summary['reporting_build']=f'{group[0][0]:08x}'
                summary['reporting_boot']=group[0][2]
                summary['boots_before_report']=(group[0][2]-summary['boot'])&0xffffffff
            yield summary
        if 4 not in group or not all(p in group for p in (8,9)):continue
        magic=group[4][0]
        if magic in (0x52544332,0x4e465231) and 10 not in group:continue
        if magic not in (0x52544331,0x52544332,0x4e465231):continue
        data=group[4]+group[8]+group[9]+(group[10] if magic!=0x52544331 else [])
        result=dict(uid=user,received_unix=row['time'],**(decode_failure(data) if magic==0x4e465231 else decode(data)))
        if 0 in group:result['reporting_build']=f'{group[0][0]:08x}';result['reporting_boot']=group[0][2]
        if magic==0x4e465231 and 0 in group:
            for name in ('wifi','io','tls','tls_buffer','tcp_reset'):
                if name in result:
                    age=(group[0][2]-result[name]['boot'])&0xffffffff
                    result[name]['boots_before_report']=age
                    result[name]['from_immediately_previous_boot']=age==1
        if 7 in group and group[7][0]==0x314b5453:
            result['reporting_worker_stack_free_bytes']=group[7][2]
            if group[7][4]&0x80000000:result['driver_beacon_inactive_seconds']=group[7][4]&0xffff
            if group[7][5]&0x80000000:result['allowed_wifi_protocol_bitmap']=group[7][5]&255
        if 5 in group and 6 in group and group[5][0]==0x4e434c31:
            result['close_request']=decode_close(group[5]+group[6])
            if 0 in group:
                age=(group[0][2]-result['close_request']['boot'])&0xffffffff
                result['close_request']['boots_before_report']=age
                result['close_request']['from_immediately_previous_boot']=age==1
        yield result
        # A new page0 starts a fresh report. Avoid duplicate output on later pages.
        pages[user]={}

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('log',nargs='?',type=Path);ap.add_argument('--uid',type=int);args=ap.parse_args()
    with args.log.open() if args.log else sys.stdin as stream:
        for report in reports((json.loads(line) for line in stream if line.strip()),args.uid):print(json.dumps(report))
