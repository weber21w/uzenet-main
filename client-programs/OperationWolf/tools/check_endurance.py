"""Longer combat budget fixtures; health/ammo refills are not game rules."""
import json,hashlib,argparse
from concurrent.futures import ThreadPoolExecutor
from check_performance import measure,OUT

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--jobs',type=int,default=1);args=ap.parse_args()
 digest=hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest()
 def run_case(pair):
   stage,players=pair
   path=OUT/'performance'/str(stage)/'endurance'/str(players)/'measurement.json'
   cached=json.loads(path.read_text()) if path.exists() else {}
   return (cached if cached.get('uze_sha256')==digest and cached.get('measurement_schema')==3 and cached['window']['fields'] in (1800,1801) else measure(players,stage=stage,combat=True,fields=1800,stress=True))
 with ThreadPoolExecutor(max_workers=max(1,min(args.jobs,6))) as pool:
  cases=list(pool.map(run_case,[(s,p)for s in range(6)for p in (1,3)]))
 report={'status':'passed' if all(c['window']['constant_30_met'] for c in cases) else 'failed',
  'uze_sha256':digest,'target_pictures_per_second':30,'windows':[c['window'] for c in cases],
  'scope':'Actual AVR combat, original quotas; test-only refills maintain health/ammo. Terminal states are not restarted. Not an unassisted playthrough.',
  'hardware_tested':False,'raster_misses':sum(c['raster_misses'] for c in cases),'lost_input_fields':sum(c['lost_input_fields'] for c in cases)}
 (OUT/'endurance-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
 assert report['status']=='passed',report
if __name__=='__main__':main()
