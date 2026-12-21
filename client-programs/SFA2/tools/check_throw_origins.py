"""Compare inverted victim positions with the original SNES OAM pixels."""
import hashlib,json
from pathlib import Path
from graphics import sprite_canvas
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
m=json.loads((O/'assets.json').read_text());blob=(O/'WALK.DAT').read_bytes()
mapping=json.loads((R/'build/recovered-combat/interaction-pose-map.json').read_text());results=[]
for key in ('ryu','ken','guy','zangief'):
 for p in sorted((R/f'build/reference-timing/throw-{key}').glob('*.json')):
  info=json.loads(p.read_text());origin=info.get('draw_origins',[[],[]])[1]
  if len(origin)!=4 or not origin[3]&128:continue
  ram=p.with_suffix('.wram').read_bytes();b=ram[0x980:0xa80]
  if b[5]!=6 or b[33]!=origin[2] or b[19]!=origin[3]:continue
  box=sprite_canvas(p.with_suffix(''),{7}).getbbox()
  if not box or box[1]==0 or box[3]==256:continue
  fid=m['fighter_registry'][0][0]+mapping['ryu'][str(origin[2])]
  desc=blob[m['frame_table_offset']+fid*14:m['frame_table_offset']+(fid+1)*14];dy=int.from_bytes(desc[6:7],'little',signed=True)
  y=int.from_bytes(b[12:14],'little');floor=int.from_bytes(b[76:78],'little');lift=round((floor-y)*5/7)
  expected=m['feet_y']-4+round((box[1]-(origin[1]+floor-y))*5/7)
  calculated=m['feet_y']-8-128*5//7-dy-lift
  assert abs(expected-calculated)<=2,(key,p.stem,expected,calculated,box,origin)
  results.append(dict(source=p.relative_to(R).as_posix(),source_top=box[1],expected_port_top=expected,port_top=calculated,old_port_top=calculated+91))
assert any(x['source'].endswith('throw-zangief/002485.json') for x in results)
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),cases=results,source_flip_origin_bias=-128,port_flip_origin_bias=-91,max_scaling_error=max(abs(x['expected_port_top']-x['port_top']) for x in results))
(O/'throw-origin-source-checks.json').write_text(json.dumps(report,indent=2))
print(dict(source_frames=len(results),max_scaling_error=report['max_scaling_error']))
