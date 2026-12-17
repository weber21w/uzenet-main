"""Physical 32-bit controller packets, not input-decoder injection."""
import json,hashlib
from check_performance import measure,OUT

def main():
 digest=hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest();cases=[]
 for ports in (1,2,3):
  cases.append(measure(3,stage=3,combat=True,fields=1800,stress=True,mouse_ports=ports))
 report={'status':'passed' if all(c['window']['constant_30_met'] for c in cases) else 'failed',
  'uze_sha256':digest,'windows':[c['window'] for c in cases],
  'scope':'Actual AVR physical controller poller; 32-bit virtual SNES-mouse packets on P1, P2, and both. Test-only resource refills; not physical hardware qualification.',
  'hardware_tested':False,'raster_misses':sum(c['raster_misses'] for c in cases),'lost_input_fields':sum(c['lost_input_fields'] for c in cases)}
 (OUT/'mouse-performance.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
 assert report['status']=='passed',report
if __name__=='__main__':main()
