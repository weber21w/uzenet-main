"""Re-execute the NES low-health timer and cue publication independently."""
import csv,hashlib,json
from capture_nes_warning import main as capture,OUT,ROOT


def main():
 rom=(ROOT/'assets/Operation Wolf (USA).nes').read_bytes()
 # Fixed-bank caller: damage >=24 selects $94 & $0f, then queues cue 15.
 # Assert these bytes before relying on the execution probes in capture().
 caller=bytes.fromhex('a531c918b017c914b01bc910901da594293fd017a90f853c853d4c07d3a594290ff0f1d006a594291ff0e9')
 start=16+7*16384+0x12dc
 assert rom[start:start+len(caller)]==caller,'NES warning caller changed'
 capture()
 def rows(name):
  with (OUT/name).open() as f:
   return [{k:int(v)for k,v in row.items()}for row in csv.DictReader(f)if int(row['frame'])>=1804]
 checks=rows('warning-checks.csv');requests=rows('warning-requests.csv')
 cues=[r for r in rows('cues.csv')if r['cue']==15]
 assert len(checks)>=33 and len(requests)>=3,(checks,requests)
 assert all(r['health']==26 for r in checks),checks
 assert all((b['counter']-a['counter'])&255==1 for a,b in zip(checks,checks[1:])),checks
 expected=[r for r in checks if not r['counter']&15]
 assert requests==expected,('Executed critical-warning branch',requests,expected)
 logical_gaps=[(b['counter']-a['counter'])&255 for a,b in zip(requests,requests[1:])]
 assert set(logical_gaps)=={16},('NES warning logical cadence',requests)
 assert len(cues)==len(requests) and all(r['caller']==0xc210 and r['health']==26 for r in cues),cues
 # Slow NES frames can postpone the NMI queue consumer. Every request must
 # publish exactly once, in order, before the following warning request.
 delays=[cue['frame']-request['frame']for cue,request in zip(cues,requests)]
 assert all(delay>=0 for delay in delays),delays
 assert all(cues[i]['frame']<requests[i+1]['frame']for i in range(len(requests)-1)),(cues,requests)
 frames=[r['frame']for r in cues];gaps=[b-a for a,b in zip(frames,frames[1:])]
 report={'status':'passed','uze_sha256':hashlib.sha256((ROOT/'default/OPWOLF.UZE').read_bytes()).hexdigest(),
 'scope':'Executed supplied NES critical-health caller and NMI cue consumer; exact logical-counter cadence, with video-field gaps reported separately because NES slowdown can stretch them; AVR suppression checked in death-debug-checks',
 'nes_rom_sha256':hashlib.sha256(rom).hexdigest(),'critical_warning_cue':15,
 'critical_warning_logical_updates':16,'logical_counter_address':0x94,'caller_pc':0xd2dc,
 'logical_updates_observed':len(checks),'request_counter_values':[r['counter']for r in requests],
 'logical_intervals':logical_gaps,'requests':requests,'publication_delays_fields':delays,
 'observed_frames':frames,'intervals_fields':gaps}
 (ROOT/'build/port/warning-reference-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
if __name__=='__main__':main()
