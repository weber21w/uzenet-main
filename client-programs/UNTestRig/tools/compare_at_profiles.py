"""Compare captured AT byte strings and observed first/completion ranges."""
import argparse,json,re,statistics
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('hardware',type=Path);p.add_argument('emulator',type=Path);p.add_argument('--output',type=Path,required=True)
a=p.parse_args();hw=json.loads((a.hardware/'results.json').read_text());emu=json.loads((a.emulator/'results.json').read_text())
hc={(c['command'],c['sleep'],c.get('echo',0),c.get('baud',115200)):c for c in hw['cases']};ec={(c['command'],c['sleep'],c.get('echo',0),c.get('baud',115200)):c for c in emu['cases']}
def read_traces(directory):
    path=directory/'traces.json'
    return [r for r in json.loads(path.read_text()) if not r['flags']] if path.exists() else []
ht,et=read_traces(a.hardware),read_traces(a.emulator)
def trace_times(row):
    return [(tick-row['tx_complete_ticks'])*row['timer_divisor']*1e6/row['clock_hz'] for tick in row['rx_ticks']]
def timeline_errors(key):
    def matches(row):return (row['command'][:-2] if row['command'].endswith('\r\n') else row['command'],row['sleep'],row['echo'],row.get('baud',115200))==key
    # Compare complete timestamp sequences, including echo and internal gaps.
    # A nearby observed trace is a fit check, not proof of model coverage.
    observed=[(r['rx_hex'],trace_times(r)) for r in ht if matches(r)]
    errors=[];shapes=[]
    for row in et:
        if not matches(row):continue
        times=trace_times(row)
        candidates=[max(abs(h-e) for h,e in zip(t,times)) for raw,t in observed
                    if raw==row['rx_hex'] and len(t)==len(times) and times]
        if candidates:errors.append(min(candidates))
        shape=[max(abs((h-t[0])-(e-times[0])) for h,e in zip(t,times)) for raw,t in observed
               if raw==row['rx_hex'] and len(t)==len(times) and times]
        if shape:shapes.append(min(shape))
    return dict(compared_samples=len(errors),best_max_abs_us=min(errors),worst_max_abs_us=max(errors),
                median_max_abs_us=statistics.median(errors),
                worst_relative_shape_us=max(shapes),median_relative_shape_us=statistics.median(shapes)) if errors else None
report=dict(hardware_cases=len(hc),emulator_cases=len(ec),hardware_samples=sum(c['summary']['samples'] for c in hc.values()),cases=[])
for key,h in hc.items():
    e=ec.get(key)
    if not e:continue
    def strings(c):
        values=[bytes.fromhex(v['hex']) for v in c['summary']['reply_variants']]
        if key[0].startswith('AT+PING='):values=[re.sub(rb'\+PING:\d+',b'+PING:<RTT>',v) for v in values]
        if key[0]=='AT+CWSTATE?':values=[re.sub(rb'(\+CWSTATE:\d+,)"(?:[^"\\]|\\.)*"',rb'\1"<SSID>"',v) for v in values]
        return sorted(set(v.hex() for v in values))
    hs,es=h['summary'],e['summary']
    report['cases'].append(dict(command=key[0],sleep=key[1],echo=key[2],baud=key[3],bytes_match=strings(h)==strings(e),
        raw_bytes_match=sorted(v['hex'] for v in hs['reply_variants'])==sorted(v['hex'] for v in es['reply_variants']),
        variable_fields=['SSID'] if key[0]=='AT+CWSTATE?' else ['RTT'] if key[0].startswith('AT+PING=') else [],
        identity_fields=key[0]=='AT+GMR',hardware_replies=strings(h),emulator_replies=strings(e),
        hardware_first_us=hs['first_reply_us'],emulator_first_us=es['first_reply_us'],
        hardware_completion_us=hs['completion_us'],emulator_completion_us=es['completion_us'],
        hardware_gap_us=hs['interbyte_us'],emulator_gap_us=es['interbyte_us'],nearest_observed_timeline=timeline_errors(key)))
a.output.write_text(json.dumps(report,indent=2)+'\n')
for c in report['cases']:
    h=c['hardware_first_us'];e=c['emulator_first_us']
    print(f'{c["command"]} sleep={c["sleep"]} bytes={c["bytes_match"]}: hardware {h["min"]:.1f}..{h["max"]:.1f} us; emulator {e["min"]:.1f}..{e["max"]:.1f} us')
