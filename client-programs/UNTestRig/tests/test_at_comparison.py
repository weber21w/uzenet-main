"""A matching first byte must not conceal a wrong pause later in the reply."""
from pathlib import Path
import json,subprocess,sys,tempfile

tool=Path(__file__).resolve().parents[1]/'tools'/'compare_at_profiles.py'
def case(echo):
    span={'min':100,'max':200}
    return dict(command='AT',sleep=0,echo=echo,summary=dict(samples=1,
        reply_variants=[{'hex':'4142'}],first_reply_us=span,
        completion_us=span,interbyte_us=span))
def trace(echo,times):
    return dict(command='AT\r\n',sleep=0,echo=echo,flags=0,rx_hex='4142',
        rx_ticks=times,tx_complete_ticks=0,timer_divisor=1,clock_hz=1000000)
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    for name,rows in [('hardware',[trace(0,[100,200]),trace(1,[100,200])]),
                      ('emulator',[trace(0,[110,210]),trace(1,[100,300])])]:
        folder=root/name;folder.mkdir()
        wifi=case(0);wifi['command']='AT+CWSTATE?'
        wifi['summary']['reply_variants']=[{'hex':('+CWSTATE:2,"'+name+'"\r\n\r\nOK\r\n').encode().hex()}]
        slow=case(0);slow['baud']=57600
        slow_trace=trace(0,[100,200] if name=='hardware' else [110,210]);slow_trace['baud']=57600
        rows.append(slow_trace)
        (folder/'results.json').write_text(json.dumps({'cases':[case(0),case(1),wifi,slow]}))
        (folder/'traces.json').write_text(json.dumps(rows))
    report=root/'report.json'
    subprocess.run([sys.executable,str(tool),str(root/'hardware'),str(root/'emulator'),
        '--output',str(report)],check=True,stdout=subprocess.PIPE)
    rows=json.loads(report.read_text())['cases']
    assert len(rows)==4 and all(r['bytes_match'] for r in rows)
    assert [r['echo'] for r in rows[:2]]==[0,1]
    assert [r['nearest_observed_timeline']['worst_max_abs_us'] for r in rows[:2]]==[10,100]
    assert [r['nearest_observed_timeline']['worst_relative_shape_us'] for r in rows[:2]]==[0,100]
    assert rows[2]['variable_fields']==['SSID'] and not rows[2]['raw_bytes_match']
    assert rows[3]['baud']==57600 and rows[3]['nearest_observed_timeline']['worst_max_abs_us']==10
print('PASS AT comparison: echo cases remain distinct; full timelines detect hidden reply pauses')
