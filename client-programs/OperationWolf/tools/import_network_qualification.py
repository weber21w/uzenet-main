"""Import identical-artifact network reports from an isolated qualification host.

Transfer authentication belongs to the release workflow. This checks file and
artifact identities; stage_release independently rechecks every timing gate.
"""
import argparse,hashlib,json,tarfile
from pathlib import Path,PurePosixPath
from check import ROOT,OUT,emulator_path

def digest(data):return hashlib.sha256(data).hexdigest()
def members(path):
 with tarfile.open(path)as archive:
  result={}
  for member in archive.getmembers():
   name=PurePosixPath(member.name)
   assert member.isfile()and not name.is_absolute()and'..'not in name.parts
   assert member.size<32*1024*1024 and member.name not in result
   result[member.name]=archive.extractfile(member).read()
 return result

def main():
 parser=argparse.ArgumentParser();parser.add_argument('--bundle',type=Path,required=True);parser.add_argument('--results',type=Path,required=True);args=parser.parse_args()
 bundle=members(args.bundle);results=members(args.results)
 manifest=json.loads(bundle['manifest.json']);assert json.loads(results['manifest.json'])==manifest
 for name,expected in manifest['files'].items():assert digest(bundle[name])==expected,name
 sha=digest((ROOT/'default/OPWOLF.UZE').read_bytes());exe=digest(emulator_path().read_bytes())
 assert manifest['uze_sha256']==sha and manifest['emulator_sha256']==exe and not manifest['original_roms_included']
 for name in ('OPWOLF.elf','OPWOLF.sym','build.json','OPWOLF.UZE'):
  assert digest((OUT/name).read_bytes())==manifest['files']['game/build/port/'+name],name
 for name in ('check.py','emulator_api.py','check_network.py','check_network_mouse.py','game_state.py'):
  assert digest((ROOT/'tools'/name).read_bytes())==manifest['files']['game/tools/'+name],name
 host=json.loads(results['host-provenance.json']);assert host['bundle_sha256']==digest(args.bundle.read_bytes())
 assert host['shared_state_layout_verified']and not host['original_roms_included']
 aggregate=json.loads(results['reports/network-mouse-checks.json']);assert aggregate['status']=='passed'and aggregate['uze_sha256']==sha and len(aggregate['cases'])==3
 driver=digest((ROOT/'tools/check_network_mouse.py').read_bytes());cases=[]
 expected=[((1,2),(0,1)),((2,1),(1,0)),((3,3),(0,1))]
 for index,(masks,owners)in enumerate(expected):
  case=json.loads(results[f'reports/network-mouse-{index}.json'])
  assert case==aggregate['cases'][index]
  assert case['status']=='passed'and case['uze_sha256']==sha and case['emulator_sha256']==exe
  assert case['controller_ports']==list(owners)
  windows=[case['physical_mouse_workload']]
  if index==1:windows.append(case['physical_mouse_repeat_workload'])
  for workload in windows:
   assert workload['measurement_driver_sha256']==driver and workload['fields_per_console']>=600
   assert [w['mouse_ports']for w in workload['windows']]==list(masks)
   assert not workload['simulation_memory_writes_during_measurement']
   for w in workload['windows']:
    d=w['deltas'];assert d['wolf_late_draws']==0 and set(w['interval_histogram_fields'])=={'2'}
    assert d['wolf_net_frame']>=d['wolf_fields']*19//20
   free=workload['free_running_all_mouse_check'];assert free['counters_sampled_before_pausing']and free['no_per_field_debugger_reads']
   for w in free['windows']:
    d=w['deltas'];assert d['wolf_fields']>=300 and not d['wolf_late_draws']and d['wolf_net_frame']>=d['wolf_fields']*19//20
  cases.append(case)
 meta=json.loads((ROOT/'official-rom.json').read_text());suite=json.loads((ROOT/'build/release-checks'/str(meta['build'])/'checks.json').read_text());assert suite['status']!='running'and suite['uze_sha256']==sha
 provenance={'status':'passed','uze_sha256':sha,'emulator_sha256':exe,'measurement_driver_sha256':driver,
             'scope':'Identical-artifact private loopback qualification on an isolated low-priority maintenance host; original accuracy checks remain local; not physical hardware testing',
             'bundle_sha256':digest(args.bundle.read_bytes()),'results_sha256':digest(args.results.read_bytes()),
             'host':host,'bundle_manifest':manifest,
             'original_case_sha256':[digest(results[f'reports/network-mouse-{i}.json'])for i in range(3)]}
 text=json.dumps(provenance,indent=2)+'\n';proof=digest(text.encode());(OUT/'network-qualification-provenance.json').write_text(text)
 for index,case in enumerate(cases):
  case['qualification_provenance_sha256']=proof
  path=OUT/f'network-mouse-{index}.json';temp=path.with_suffix('.tmp');temp.write_text(json.dumps(case,indent=2)+'\n');temp.replace(path)
 print(json.dumps({'imported_cases':3,'uze_sha256':sha,'qualification_provenance_sha256':proof},indent=2))

if __name__=='__main__':main()
