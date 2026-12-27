#!/usr/bin/env python3
"""Compare linked assembly paths with frozen C103: pixels, state, ABI and cycles."""
import hashlib,json,random,runpy,subprocess
from pathlib import Path
from cuzebox_session import launch
root=Path(__file__).resolve().parents[2];build=root/'arcade/game-128k';elf=build/'DIGDUG-arcade-128k.elf'
# The C103 comparison assumes a58-cell pool and ordinary scene storage.
# New footer builds validate their storage/ABI contract and full capacity.
if 'arcade_scene_spill' in subprocess.check_output(['avr-nm','-n',str(elf)],text=True):
 for helper in ('test_scene_footer_cuzebox.py','test_ram_tiles_cuzebox.py'):
  runpy.run_path(str(Path(__file__).with_name(helper)),run_name='__main__')
 footer=json.loads((build/'cuex-scene-footer.json').read_text());capacity=json.loads((build/'cuex-ram-tiles.json').read_text())
 assert footer['passed'] and footer['elf_sha256']==capacity['elf_sha256']
 result=dict(passed=True,elf_sha256=footer['elf_sha256'],cases=footer['cases']+len(capacity['cases']),reports=['cuex-scene-footer.json','cuex-ram-tiles.json'],scope='Footer-build compatibility entry point: actual split scene storage/ABI guards and full tile capacity; historical C10358-cell comparison does not apply.')
 (build/'cuex-assembly-critical.json').write_text(json.dumps(result,indent=2)+'\n')
 print('Critical assembly: PASS (footer lifecycle/ABI and full tile capacity)')
 raise SystemExit
rng=random.Random(104);tiles=[]
for n in range(64):
 tiles.append(dict(x=rng.randrange(256),y=rng.choice([rng.randrange(288),8,16,248,256,264,272,280,288,65535]),camera=rng.choice([8,12,16,48,72,80]),source=rng.randrange(80,114),flags=rng.choice([0,1,2,3,64,65,66,67]),tile=rng.choice([142,162,182,202,0,57,58,127]),used=rng.choice([0,1,56,57,58]),phase=1,pulse=rng.choice([227,229,230,231,232,233,253]),closed=n%13==0))
for x,y in [(0,104),(48,104),(216,104),(48,256),(218,106),(50,104),(48,106),(223,279)]:
 for tile in [142,0]:tiles.append(dict(x=x,y=y,camera=72,source=80,flags=1,tile=tile,used=0,phase=0,pulse=253,closed=0))
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def check(elf):
 out=[]
 with launch(root/'../../../cuzebox-ex/cuzebox',elf.with_suffix('.uze'),elf) as s:
  s.mark_stack();s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(20);s.run_to('ArcadeFrame')
  g=s.memory('arcade_game_state',54);g[19]=1;s.write('arcade_game_state',g);s.write('arcade_intro',[0]);s.write('arcade_life',[0,0,2,0]);s.step_out()
  def begin(name,args):
   s.run_to(name);before=s.command('READ_REGS');s.command(f'WRITE_MEM IO 95 {before["sreg"]&127}')
   for reg,value in args.items():s.command(f'WRITE_REG R{reg} {value}')
   return before,s.memory('vram',1008),s.memory('arcade_scene_count')
  def finish(before,original,count):
   after=s.step_out();assert after['regs'][1]==0
   assert all(after['regs'][r]==before['regs'][r] for r in [*range(2,18),28,29]),'ABI saved register clobbered'
   return after,(after['cycle']-before['cycle'])&0xffffffff
  for case in tiles:
   before,original,count=begin('ArcadeBlitTile',{24:case['x'],22:case['y']&255,23:case['y']>>8,20:case['source'],18:case['flags']})
   previous={name:s.memory(name) for name in ['sync_phase','sync_pulse','arcade_camera_y','arcade_draw_closed']}
   s.write('vram',[case['tile']]*1008);s.write('ram_tiles',[165]*1856);s.write('ram_tiles_restore',[90]*174);s.write('free_tile_index',[case['used']])
   for name,key in [('sync_phase','phase'),('sync_pulse','pulse'),('arcade_camera_y','camera'),('arcade_draw_closed','closed')]:s.write(name,[int(case[key])])
   after,cycles=finish(before,original,count)
   data={name:s.memory(name,size) for name,size in [('vram',1008),('ram_tiles',1856),('ram_tiles_restore',174),('free_tile_index',1),('arcade_draw_closed',1),('sprites',4)]}
   # Skipped calls preserve the natural scratch descriptor, which depends on
   # draw scheduling rather than the helper's functional result.
   if data['free_tile_index']==[case['used']] and data['ram_tiles']==[165]*1856:data.pop('sprites')
   out.append(dict(kind='tile',case=case,cycles=cycles,state_sha256=hashlib.sha256(json.dumps(data,sort_keys=True).encode()).hexdigest()))
   s.write('vram',original);s.write('arcade_scene_count',count);s.write('free_tile_index',[0])
   for name,value in previous.items():s.write(name,value)
   s.command(f'WRITE_MEM IO 95 {before["sreg"]}')
  for bg in [140,142,162,182,202]:
   for x,y,index in [(0,0,0),(216,280,31),(88,168,15)]:
    before,original,count=begin('SceneOverlay',{24:x,22:y&255,23:y>>8,20:110})
    cell=y//8*28+x//8;map=original.copy();map[cell]=bg;s.write('vram',map);s.write('arcade_scene_count',[index]);s.write('arcade_scene_restore',[90]*64)
    after,cycles=finish(before,original,count);expected=map.copy();expected[cell]=238
    assert s.memory('vram',1008)==expected and s.memory('arcade_scene_count')==[index+1]
    records=s.memory('arcade_scene_restore',64);assert records[index*2:index*2+2]==list((cell|((bg-140)<<10)).to_bytes(2,'little'))
    assert records[:index*2]==[90]*(index*2) and records[index*2+2:]==[90]*(62-index*2)
    out.append(dict(kind='overlay',background=bg,x=x,y=y,index=index,cycles=cycles))
    s.write('vram',original);s.write('arcade_scene_count',[0]);s.command(f'WRITE_MEM IO 95 {before["sreg"]}')
  for count in [0,1,8,24,32]:
   before,original,oldcount=begin('RestoreSceneTiles',{});records=[];expected=original.copy()
   for n in range(count):
    cell=56+(n*29)%896;bg=[140,142,162,182,202][n%5];records.extend((cell|((bg-140)<<10)).to_bytes(2,'little'));expected[cell]=bg
   s.write('arcade_scene_count',[count]);s.write('arcade_scene_restore',records+[90]*(64-len(records)))
   after,cycles=finish(before,original,oldcount);assert s.memory('vram',1008)==expected and s.memory('arcade_scene_count')==[0]
   out.append(dict(kind='restore',count=count,cycles=cycles));s.write('vram',original);s.command(f'WRITE_MEM IO 95 {before["sreg"]}')
  usage=s.stack_usage()
 return dict(elf_sha256=sha(elf),uze_sha256=sha(elf.with_suffix('.uze')),rows=out,**usage)
result=check(elf);baseline=check(build/'DIGDUG-arcade-128k-iter103.elf')
for new,old in zip(result['rows'],baseline['rows']):
 assert {k:v for k,v in new.items() if k!='cycles'}=={k:v for k,v in old.items() if k!='cycles'},(new,old)
 new['baseline_cycles']=old['cycles'];new['cycles_saved']=old['cycles']-new['cycles']
result.update(passed=True,baseline_elf_sha256=baseline['elf_sha256'],cases=len(result['rows']),scope='Linked C103 vs assembly: isolated calls with IRQs disabled, full pixel/restore state, valid overlay backgrounds,0..32 restore entries,ABI callee-saved and zero register. Runtime IRQ tests separate.')
(build/'cuex-assembly-critical.json').write_text(json.dumps(result,indent=2)+'\n')
print('Critical assembly: PASS',result['cases'],'linked C/assembly comparisons with ABI and cycle checks')
