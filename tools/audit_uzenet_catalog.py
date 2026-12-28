#!/usr/bin/env python3
"""Audit a saved public catalog against a pinned Uzenet source snapshot.

This records source evidence and deployment gaps, not runtime certification.
It never downloads ROM payloads, changes a release, or edits the source tree.
"""
import argparse
import collections
import hashlib
import html
import json
import os
from pathlib import Path
import re

ALIASES = {
    45:'3dBilliards',133:'Lolo',116:'AlchemistsFolly',3:'Amoebax',29:'Barbarian',
    5:'BlockAttack',39:'BoneShakers',6:'CatacombsOfTheDamned',75:'CatacombsOfTheDamnedEX',
    35:'fujinet-chinese-checkers',4:'ColumnsUzenet',131:'DigDug',77:'FreeTennis',
    19:'FrogFeast',8:'fujinet-5cardstud',13:'fujinet-battleship',17:'fujinet-checkers',
    15:'fujinet-connect-four',16:'fujinet-reversi',14:'fujinet-holdem',9:'fujinet-fujirkle',12:'fujinet-fujitzee',
    36:'GoldenAxeWarrior',68:'IK748-main',72:'IKD',22:'Joust',25:'JumpnBump',
    31:'KittyBros',41:'Lichess',26:'LinksAwakening',57:'MarbleMadness',88:'MegaBomber',
    21:'MegaBomber',20:'MegaBomber',2:'DoomNew',23:'Megatris',34:'MoleMania',
    52:'OperationWolf',32:'PunchOut',47:'SamuraiShodown4',130:'SpyVsSpy',1:'SFA2',
    74:'tankfu-3.2',107:'Zelda3',54:'OregonTrail',67:'TowerOfRubble',118:'UHP48',
    44:'UMK3',61:'UPETem',112:'UTI86',117:'UTI89',114:'UChip8',115:'UCHIP8',40:'../UzenetBrowser',7:'UzenetRadio',
    37:'UNTool',84:'UzeNetBrowserV2',80:'UzeNetIRC',60:'UNOS',70:'UzePrion',71:'UzeSWOS',
    10:'WolfenduinoEX',18:'Zombienator',
}
SKIP = {'build','tests','test','tools','reference','references','disassembly','third_party',
        'vendor','firmware-client','data','assets','audio','music','.git','release','dist'}
CANON = {
 'un_minimal.c':'custom-firmware/client/un_minimal.c',
 'un_minimal.h':'custom-firmware/client/un_minimal.h',
 'un_minimal_avr.S':'custom-firmware/client/un_minimal_avr.S',
 'un_wire.h':'custom-firmware/include/un_wire.h',
 'un_coproc_boot.h':'custom-firmware/client/un_coproc_boot.h',
 'uzenet_boot_client.c':'uzenet-uzebox-client/uzenet_boot_client.c',
 'uzenet_boot_client.h':'uzenet-uzebox-client/uzenet_boot_client.h',
}
def norm(s): return re.sub('[^a-z0-9]','',s.lower())
def digest(data): return hashlib.sha256(data).hexdigest()
COMMENT_OR_QUOTE=re.compile(r'//|/\*|["\']')
STRING_END={q:re.compile(r'\\.|'+re.escape(q),re.S) for q in ('"',"'")}
def text(path):
 s=path.read_text(errors='replace');out=[];i=0
 # Linear C-comment removal, preserving string literals and line numbers.
 while i<len(s):
  token=COMMENT_OR_QUOTE.search(s,i)
  if not token:
   out.append(s[i:]);break
  out.append(s[i:token.start()]);i=token.start()
  if s[i:i+2] in ('/*','//'):
   block=s[i:i+2]=='/*';end=s.find('*/' if block else '\n',i+2)
   end=len(s) if end<0 else end+(2 if block else 0)
   out.append(' '+'\n'*s[i:end].count('\n'));i=end
  elif s[i] in ('"',"'"):
   start=i;quote=s[i];i+=1
   while i<len(s):
    ending=STRING_END[quote].search(s,i)
    if not ending:i=len(s);break
    i=ending.end()
    if ending.group()==quote:break
   out.append(s[start:i])
 return ''.join(out)
def clean_bytes(path): return path.read_bytes().replace(b'\r\n',b'\n')
def source_files(project):
 for directory,dirs,files in os.walk(project):
  dirs[:]=[d for d in dirs if d not in {'build','tests','test','tools','reference','references','.git','release','dist','disassembly','.build','network-test','emulator','assets','data','audio','music','_sync','test-roms','diagnostics','signup-terms','checkout','node_modules','__pycache__','savestates'} and not d.endswith('-disassembly-master')]
  for name in files:yield Path(directory)/name

def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--source',type=Path,required=True)
 p.add_argument('--commit',required=True)
 p.add_argument('--catalog',type=Path,required=True)
 p.add_argument('--extra-root',type=Path,action='append',default=[])
 p.add_argument('--output',type=Path,required=True)
 p.add_argument('--release-index',type=Path,help='Prior clean-snapshot audit used only for original tracked ROM hashes; required for modified snapshots.')
 a=p.parse_args();root=a.source.resolve();programs=root/'client-programs'
 baseline=json.loads((root/'.audit-base.json').read_text()) if (root/'.audit-base.json').exists() else {}
 catalog=json.loads(a.catalog.read_text())['roms'];projects={norm(d.name):d for d in programs.iterdir() if d.is_dir()}
 metadata={};binary=collections.defaultdict(list)
 for f in programs.rglob('official-rom.json'):
  try:
   m=json.loads(f.read_text());rid=m.get('room_rom_id')
   if rid:metadata.setdefault(rid,[]).append((f.parts[len(programs.parts)],m.get('build')))
  except (ValueError,UnicodeError):pass
 if a.release_index:
  release_index=json.loads(a.release_index.read_text())
  if release_index['source_commit']!=a.commit or release_index.get('modified_snapshot'):
   p.error('release index must describe the same unmodified base commit')
  for entry in release_index['entries']:
   binary[entry['sha256']].extend(entry['published_binary_matches'])
 elif baseline.get('modified_snapshot'):
  p.error('modified snapshots require --release-index from the original clean snapshot')
 else:
  for f in programs.rglob('*'):
   if f.suffix.lower()=='.uze' and f.is_file():binary[digest(f.read_bytes())].append(str(f.relative_to(root)))
 canon={n:clean_bytes(root/v) for n,v in CANON.items() if (root/v).exists()}
 rows=[]
 for g in catalog:
  print('Auditing',g['id'],g['title'],flush=True)
  rid=g['room_rom_id'];name=ALIASES.get(g['id']);project=None;origin='github';mapping=None
  if name:project=programs/name;mapping='explicit catalog ID'
  elif rid in metadata:project=programs/metadata[rid][0][0];mapping='official-rom.json'
  else:
   key=norm(g['title']);hits=[(k,d) for k,d in projects.items() if key==k or (len(k)>3 and key.startswith(k))]
   if hits:project=max(hits,key=lambda t:len(t[0]))[1];mapping='normalized title'
  if project is None or not project.is_dir():
   name=name or g['title'].split(' - ')[0].split(' (')[0]
   if g['id'] not in ALIASES and norm(name) in projects:
    project=projects[norm(name)];mapping='normalized short title'
   for base in (a.extra_root if project is None or not project.is_dir() else []):
    choices={norm(d.name):d for d in base.iterdir() if d.is_dir()}
    if (base/name).is_dir():project=base/name;origin='local-only';mapping='explicit local project';break
    if g['id'] not in ALIASES and norm(name) in choices:project=choices[norm(name)];origin='local-only';mapping='normalized local project';break
  item={k:g.get(k) for k in ('id','title','room_rom_id','build','sha256','category','channel','file_name')}
  item.update(source_origin=origin,source_path=str(project) if project and project.is_dir() else None,mapping=mapping,
              published_binary_matches=binary.get(g['sha256'],[]),evidence={},vendor_differences=[],findings=[])
  if not item['source_path']:
   item['source_origin']='missing';item['findings'].append('Source not found in pinned GitHub tree or supplied local roots.')
   item['status']='source-missing';rows.append(item);continue
  if project.name in baseline.get('local_imports',[]):
   origin=item['source_origin']='staged-local-import'
   item['findings'].append('Local-only project imported and migrated in the isolated candidate; absent from the pinned GitHub commit.')
  if origin=='local-only':item['findings'].append('Published title has no matched project in pinned GitHub revision; local source needs reconciliation.')
  own=[];vendor=[]
  for f in sorted(source_files(project)):
   if not f.is_file():continue
   rel=f.relative_to(project)
   if any(x in ('build','tests','test','tools','reference','references','.git','release','dist') for x in rel.parts[:-1]):continue
   if f.name in canon:
    b=clean_bytes(f);vendor.append(f)
    if b!=canon[f.name]:item['vendor_differences'].append({'path':str(rel),'canonical':CANON[f.name], 'sha256':digest(b),'canonical_sha256':digest(canon[f.name])})
   if f.suffix.lower() not in ('.c','.cpp','.h','.s','.inc') or f.stat().st_size>500000:continue
   if any(x in SKIP for x in rel.parts[:-1]) or f.name in canon:continue
   own.append((str(rel),text(f)))
  features={
    'coprocessor_binary_open':r'\bucp_boot_open(?:_exact|_raw)?\s*\(',
    'pa7_session':r'\bum_(?:start|reconnect)\s*\(|\bump_begin\s*\(',
    'binary_boot_tunnel':r'\bUzenetBoot(?:Client)?(?:Init|Start|WaitForLink|Poll|OpenDefault|Identify|Wait|Exchange)\s*\(',
    'slim_input_stream':r'\b(?:UM_START_OPT_INPUT_SLIM|UN_INPUT_SLIM_WRITE|UN_INPUT_SLIM_FRAME)\b',
    'status_push':r'\b(?:UM_START_OPT_STATUS_PUSH|UN_STATUS_FRAME)\b',
    'name_push':r'\b(?:UM_START_OPT_NAME_PUSH|UN_NAME_FRAME)\b',
    'session_names':r'\b(?:UM_NAME_GET|UM_DISPLAY_NAME|UM_PROFILE_GET)\b',
    'binary_baud':r'\bum_set_baud(?:_cap|_warm)?\s*\(|\bUN_SET_BAUD\b',
    'warm_cancel':r'\b(?:um_cancel|um_cancel_bounded|um_session_reusable)\b',
    'link_start_flag':r'\bUN_SET_BAUD_FLAG_LINK_START\b',
    'legacy_at_strings':r'AT\+(?:UART(?:_CUR|_DEF)?|CIPSEND|COPROC|UNLINK|CIPSTART|SAVETRANSLINK)(?:=|\\r)|["\']\+\+\+["\']',
  }
  for feature,pattern in features.items():
   hits=[{'path':n,'line':s[:m.start()].count('\n')+1,'text':s[m.start():m.start()+90].split('\n')[0]} for n,s in own if (m:=re.search(pattern,s))]
   if hits:item['evidence'][feature]=hits
  if item['vendor_differences']:item['findings'].append('Vendored shared clients differ from the pinned canonical files; review differences and rebuild.')
  if 'legacy_at_strings' in item['evidence']:item['findings'].append('Legacy AT strings present in product source; verify reachability and replace startup dependencies where applicable.')
  if not any(k in item['evidence'] for k in ('coprocessor_binary_open','pa7_session','binary_boot_tunnel')):
   item['findings'].append('No standard startup entry identified automatically; inspect assembly/custom transport before certifying.')
  if not item['published_binary_matches']:item['findings'].append('Published binary hash has no matching tracked ROM in pinned GitHub snapshot; source checks do not certify the live build.')
  item['status']='review-required' if item['findings'] else 'tracked-release-hash-found'
  item['deployment_verified']=False
  rows.append(item)
 report={'catalog_url':'https://uzenet.us/api/roms','source_repository':'https://github.com/weber21w/uzenet-main','source_commit':a.commit,
         'scope':'Source compatibility and published-hash reconciliation; no runtime certification or publication performed.',
         'modified_snapshot':bool(baseline.get('modified_snapshot')),
         'feature_policy':'Streaming, voice and coprocessor extensions are optional and must fit the game; tagged UART-v4 lockstep remains supported.',
         'catalog_sha256':digest(a.catalog.read_bytes()),'counts':dict(collections.Counter(r['status'] for r in rows)),
         'source_origins':dict(collections.Counter(r['source_origin'] for r in rows)),'entries':rows}
 a.output.mkdir(parents=True,exist_ok=True);(a.output/'audit.json').write_text(json.dumps(report,indent=2)+'\n')
 body=''.join('<tr>'+''.join('<td>'+html.escape(str(v))+'</td>' for v in (r['id'],r['title'],r['build'],r['source_origin'],', '.join(r['evidence']),len(r['vendor_differences']),'; '.join(r['findings']) or r['status']))+'</tr>' for r in rows)
 (a.output/'audit.html').write_text('<!doctype html><meta charset="utf-8"><title>Uzenet firmware audit</title><style>body{font:14px system-ui;margin:24px;background:#101721;color:#e7edf5}table{border-collapse:collapse;width:100%}th,td{padding:9px;border:1px solid #445;text-align:left;vertical-align:top}th{position:sticky;top:0;background:#234}h1{font-size:23px}</style><h1>Uzenet Try firmware audit</h1><p>GitHub '+html.escape(a.commit)+'. '+html.escape(report['scope'])+'</p><p>'+html.escape(str(report['counts']))+'</p><table><thead><tr><th>ID</th><th>Title</th><th>Live build</th><th>Source</th><th>Techniques found</th><th>Different shared files</th><th>Findings</th></tr></thead><tbody>'+body+'</tbody></table>')
 print(json.dumps({k:report[k] for k in ('source_commit','counts','source_origins')}))
 for row in rows:
  if row['source_origin']!='github':print(row['id'],row['title'],row['source_origin'],row['source_path'])
if __name__=='__main__':main()
