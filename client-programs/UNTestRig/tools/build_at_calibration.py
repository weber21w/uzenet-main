"""Generate deterministic ESP8266 AT timing profiles from wire captures."""
import argparse,json
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--hardware',type=Path);p.add_argument('--emulator',type=Path)
p.add_argument('--base-fixture',type=Path,help='append new cases while preserving every existing measured profile')
p.add_argument('--header',type=Path,required=True);p.add_argument('--fixture',type=Path,required=True)
p.add_argument('--echo',type=Path)
p.add_argument('--additional',type=Path,action='append',default=[],help='additional measured commands from the same firmware/baud')
a=p.parse_args()
if a.base_fixture:
    assert not a.hardware and not a.echo,'base fixture already includes its original observations'
    original=json.loads(a.base_fixture.read_text())
    assert original['firmware_build']=='805b233a'
    rows=list(original['reply_readiness_profiles']);previous_cases=list(original['hardware_cases'])
    cases=[];traces=[]
else:
    if not a.hardware:p.error('--hardware or --base-fixture is required')
    hw=json.loads((a.hardware/'results.json').read_text());traces=json.loads((a.hardware/'traces.json').read_text())
    assert len(hw['cases'])==16 and all(c['summary']['valid_samples']==32 for c in hw['cases'])
    rows=[];previous_cases=[];cases=list(hw['cases'])
# Separate UART serialization from module readiness. The captured SDK query
# reports 115273; its 80 MHz clock divider is 694, or 86.75 us per 8N1 byte.
if a.echo:
    cases+=json.loads((a.echo/'results.json').read_text())['cases']
    traces+=json.loads((a.echo/'traces.json').read_text())
for directory in a.additional:
    extra=json.loads((directory/'results.json').read_text())
    assert 'error' not in extra and all(c['summary']['valid_samples']==c['summary']['samples'] for c in extra['cases'])
    cases+=extra['cases'];traces+=json.loads((directory/'traces.json').read_text())
assert len({(c['command'],c['sleep'],c['echo'],c.get('baud',115200)) for c in cases})==len(cases), 'duplicate calibration cases'
assert not {(c['command'],c['sleep'],c['echo'],c.get('baud',115200)) for c in previous_cases}&{(c['command'],c['sleep'],c['echo'],c.get('baud',115200)) for c in cases},'case already exists in base fixture'
for case in cases:
    wire=case['command']+'\r\n'
    baud=case.get('baud',115200);base=10*(80000000//baud)/80
    samples=[r for r in traces if r['command']==wire and r['sleep']==case['sleep'] and r['echo']==case['echo'] and r.get('baud',115200)==baud and not r['flags']]
    assert 1<=len(samples)<=32 and all(r['clock_hz']==28636363 and r['timer_divisor']==8 for r in samples)
    delays=[round(max(0,r['first_rx_us']-base)*28636363/1e6) for r in samples]
    replies=[round(max(0,r['first_reply_us']-base)*28636363/1e6) for r in samples]
    pauses=[]
    for r in samples:
        # Ignore the echo/reply boundary: it already has its own deadline.
        # 25 us beyond a frame excludes the approximately 6.7 us polling noise.
        gaps=[i+1 for i,g in enumerate(r['interbyte_us']) if g>base+25 and
              not (r['echo'] and i+1==len(wire))]
        assert len(gaps)<=1, 'extend the fixture before replaying multiple pauses'
        if gaps:
            offset=gaps[0]
            deadline=round((r['rx_ticks'][offset]-r['tx_complete_ticks'])*8-base*28636363/1e6)
            pauses.append(dict(offset=offset,cycles=deadline))
        else:pauses.append(dict(offset=0,cycles=0))
    assert len(delays)==case['summary']['samples']
    rows.append(dict(command=wire,sleep=case['sleep'],echo=case['echo'],baud=baud,cycles=delays,reply_cycles=replies,pauses=pauses))
fixture=dict(firmware_build='805b233a',requested_bauds=sorted({r['baud'] for r in rows}),
    sample_counts_per_case=sorted({len(r['cycles']) for r in rows}),
    total_observed_samples=sum(len(r['cycles']) for r in rows),
    scope='Measured ESP8266 modem-sleep '+('/'.join(str(s) for s in sorted({r['sleep'] for r in rows})))+'; IRQ-off AVR register observations; CPU light sleep not profiled.',
    uart_frames_us={b:10*(80000000//b)/80 for b in {r['baud'] for r in rows}},hardware_cases=previous_cases+cases,reply_readiness_profiles=rows,
    limits=['Observed samples are not guaranteed worst-case bounds.','Replay covers measured first-byte readiness and pauses above 25 us beyond a UART frame; network results remain host supplied.'])
a.fixture.parent.mkdir(parents=True,exist_ok=True);a.fixture.write_text(json.dumps(fixture,indent=2)+'\n')
code=['/* Generated from UNTestRig hardware profile 805b233a.',
      ' * Deterministic phase selection avoids additional unsaved RNG state.',
      ' * Only measured command/baud/modem-sleep combinations apply. */',
      'typedef struct {const char *command; uint8 sleep,echo,count; uint32 baud,cycles[32],replies[32]; struct {uint16 offset; uint32 cycles;} pauses[32];} cu_at_capture_profile_t;',
      'static const cu_at_capture_profile_t cu_at_capture_profiles[]={']
for r in rows:code.append('  {'+json.dumps(r['command'])+','+str(r['sleep'])+','+str(r['echo'])+','+str(len(r['cycles']))+','+str(r['baud'])+',{'+','.join(map(str,r['cycles']))+'},{'+','.join(map(str,r['reply_cycles']))+'},{'+','.join('{'+str(g['offset'])+','+str(g['cycles'])+'}' for g in r['pauses'])+'}},')
code+=['};','static const cu_at_capture_profile_t *cu_esp_at_capture_find(const char *command){',
       ' for(auint i=0;i<CU_ARRLEN(cu_at_capture_profiles);i++){',
       '  const cu_at_capture_profile_t *p=&cu_at_capture_profiles[i];',
       '  if(p->baud==esp_state.baud_rate&&p->sleep==esp_state.sleep_mode&&p->echo==!!(esp_state.state&ESP_ECHO)&&!strcmp(p->command,command))return p;',
       ' }return NULL;','}',
       'static auint cu_esp_at_capture_delay(const char *command, uint8 reply){',
       ' const cu_at_capture_profile_t *p=cu_esp_at_capture_find(command);if(!p)return 0u;',
       ' auint slot=(esp_state.last_cycle_tick/ESP_AT_MS_DELAY)%p->count;',
       ' return reply?p->replies[slot]:p->cycles[slot];','}',
       'static void cu_esp_at_capture_pause(const char *command,auint reply_base){',
       ' const cu_at_capture_profile_t *p=cu_esp_at_capture_find(command);if(!p)return;',
       ' auint slot=(esp_state.last_cycle_tick/ESP_AT_MS_DELAY)%p->count;',
       ' if(!p->pauses[slot].cycles)return;',
       ' for(auint i=0;i<CU_ARRLEN(esp_state.delay_len);i++)if(!esp_state.delay_len[i]){',
       '  esp_state.delay_len[i]=p->pauses[slot].cycles;',
       '  esp_state.delay_pos[i]=(reply_base+p->pauses[slot].offset)%sizeof(esp_state.read_buf);',
       '  if(!strncmp(command,"AT+CIPSTART=",12)){',
       '   esp_state.delay_len[i]-=p->cycles[slot];',
       '   esp_state.delay_pos[i]|=CU_ESP_CAPTURE_RELATIVE|(reply_base<<CU_ESP_CAPTURE_BASE_SHIFT);',
       '  }return;',
       ' }','}']
a.header.write_text('\n'.join(code)+'\n')
print(f'Generated {len(rows)} readiness profiles; {sum(len(r["cycles"]) for r in rows)} observed samples; {sum(bool(g["cycles"]) for r in rows for g in r["pauses"])} internal pauses.')
