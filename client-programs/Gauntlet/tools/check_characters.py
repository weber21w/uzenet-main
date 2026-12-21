"""Exercise every character pairing, sprite bank and class speed on the AVR."""
import json,socket,struct,subprocess,time,shutil,sys
import check_emulator
from PIL import Image
from check_emulator import Api,ROOT,OUT
from level_pack import read_level_pack

def main():
 global OUT
 palettes_only='--palettes-only' in sys.argv
 if '--firmware-dir' in sys.argv:
  OUT=ROOT/sys.argv[sys.argv.index('--firmware-dir')+1];check_emulator.OUT=OUT
 d=ROOT/'build/character-check';d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL*.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','FRNT*.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nDisplayGameOnly=1\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(d/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
 api=None;report={'passed':False,'pairings':[],'pixels_verified':0,'scope':'palette loading and corrupt-file handling' if palettes_only else 'character rendering and movement'}
 try:
  end=time.monotonic()+20
  while api is None:
   try:api=Api(port)
   except OSError:
    if time.monotonic()>end:raise
    time.sleep(.1)
  sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  off=json.loads((OUT/'level1.json').read_text())['regions']
  heroes=(OUT/'HEROES.DAT').read_bytes()
  records=[heroes[16+i*3204:16+(i+1)*3204] for i in range(4)]
  # Every level palette and all 16 ordered character pairs must fit losslessly.
  maximum=0
  for p in OUT.glob('LVL*.DAT'):
   bg=read_level_pack(p)[16:32]
   for a in range(4):
    for b in range(4):
     pool=[0]*16;pool[0]=bg[0];pool[5]=bg[5];pool[14]=31;pool[15]=15;used={0,5,14,15}
     for index,value in enumerate(bg+records[a][:3]+records[b][:3]):
      match=next((i for i in range(1 if index>=16 else 0,16) if i in used and pool[i]==value),None)
      if match is None:
       match=next((i for i in range(1,16) if i not in used),None)
       assert match is not None,(p.name,a,b,'palette full',value)
       pool[match]=value;used.add(match)
     maximum=max(maximum,len(used))
  report['maximum_overlay_colors']=maximum
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def put(region,a,data):
   for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,data[i:i+128])))
  def write(n,v,z=1):put('SRAM',sym[n],v.to_bytes(z,'little'))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def step(mask=0):
   api.command(f'SET_INPUT 0 {mask} 20');api.command('STEP_INTO');run('gauntlet_update_begin');run('gauntlet_frame_ready')
  run('gauntlet_frame_ready')
  def load(a,b):
   guard=sym['__bss_end']&65535
   if palettes_only:put('SRAM',guard,bytes([165])*64)
   write('player_class',a);put('SRAM',sym['other']+28,bytes([b]));write('player_count',2)
   write('gauntlet_level_request',0);api.command('STEP_INTO');run('gauntlet_level_loaded');run('gauntlet_frame_ready')
   assert read('player_class')==a and api.memory('SRAM',(sym['other']+28)&4095,1)==bytes([b])
   assert not read('s240_error')
   if palettes_only:assert api.memory('SRAM',guard,64)==bytes([165])*64,('loader stack guard',a,b)
   write('monster_work_limit',0);write('monster_paused',2)
   table=api.memory('SPIRAM',126912,88);pool=table[64:80]
   if 'hero_colors' in sym:
    assert api.memory('SRAM',sym['hero_colors'],17)==pool+bytes([table[83]|(table[87]<<4)]),('persistent hero colors',a,b)
    assert api.memory('SRAM',sym['hero_background'],32)==table[:32],('persistent background palette',a,b)
   for who,hero in enumerate((a,b)):
    rec=records[hero];mapping=table[80+who*4:84+who*4]
    assert all(pool[mapping[c+1]]==rec[c] for c in range(3))
    expected=bytes(mapping[v>>4]*16+mapping[v&15] for v in rec[4:3076])
    assert api.memory('SPIRAM',120256+who*3072,3072)==expected,(a,b,'poses',who)
    expected=bytes(v for c in rec[3076:] for v in (mapping[c>>6]*16+mapping[(c>>4)&3],mapping[(c>>2)&3]*16+mapping[c&3]))
    assert api.memory('SPIRAM',126400+who*256,256)==expected,(a,b,'projectiles',who)
  def picture(a,b,pose,view):
   write('view_player',view);write('player_pose',pose);write('player_px',144+(pose&3),2);write('player_py',80+(pose&3),2)
   write('s240_x',32,2);write('s240_y',8,2)
   data=struct.pack('<7H15B',182+(pose&3),102+(pose&3),9999,0,0,32,8,22,12,0,0,9,23-pose,0,0,0,0,0,0,0,0,b)
   put('SRAM',sym['other'],data)
   missiles=[(163,118,pose%8,60),(207,122,(pose+4)%8,60)]
   put('SRAM',sym['shots'],b''.join(struct.pack('<HHBB',*s) for s in missiles))
   api.frames(4);run('gauntlet_frame_ready');api.frames(2)
   label=f'{a}-{b}-{pose}-{view}';path=d/f'{label}.bmp';api.screenshot(path)
   raw=Image.open(path).convert('RGB');out=Image.new('RGB',(240,192))
   pack=(OUT/'LVL000.DAT').read_bytes();tiles=pack[32:4128];bg=pack[16:32]
   live=api.memory('SPIRAM',4128,7680);refs=live[:3840];attrs=live[3840:]
   players=[(read('player_px',2),read('player_py',2),pose,a),(182+(pose&3),102+(pose&3),23-pose,b)]
   bad=0
   for y in range(8,192):
    for x in range(240):
     xx,yy=x+32,y+8;cell=yy//8*64+xx//8
     v=tiles[refs[cell]*16+(yy&7)*2+(xx&7)//4];color=bg[attrs[cell]*4+((v>>(6-2*(xx&3)))&3)]
     for px,py,frame,hero in players[::(-1 if view else 1)]:
      sx,sy=xx-px,yy-py
      if 0<=sx<16 and 0<=sy<16:
       v=records[hero][4+frame*128+sy*8+sx//2];sp=(v>>(0 if sx&1 else 4))&15
       if sp:color=records[hero][sp-1]
     for who,(px,py,direction,life) in enumerate(missiles):
      sx,sy=xx-px+2,yy-py+2
      if 0<=sx<8 and 0<=sy<8:
       rec=records[(a,b)[who]];v=rec[3076+direction*16+sy*2+sx//4];sp=(v>>(6-2*(sx&3)))&3
       if sp:color=rec[sp-1]
     want=((color&7)*255//7,((color>>3)&7)*255//7,(color>>6)*85)
     actual=raw.getpixel((8+int(((x+.5)*6-2)*624/1440),37+y));out.putpixel((x,y),actual);bad+=actual!=want
   out.save(path.with_suffix('.png'));assert not bad,(label,bad)
   assert not read('s240_missed'),label
   report['pixels_verified']+=240*184
   run('gauntlet_frame_ready')
  for a in range(4):
   for b in range(4):
    load(a,b);report['pairings'].append([a,b])
    if not palettes_only and b==(a+1)%4:
     for pose in (0,7,8,15,16,23):picture(a,b,pose,pose&1)
    write('view_player',0)
   if palettes_only:
    print('Verified palettes',a,flush=True)
    continue
   # Isolate speed from scenery, collision and camera clamps.
   for n in ('LEVEL_BLOCKED','LEVEL_OCCUPANCY'):put('SPIRAM',off[n],bytes(3840))
   put('SPIRAM',11840,bytes(3840));put('SRAM',sym['active_bits'],bytes(16))
   write('monster_paused',0);write('player_count',1);write('player_px',240,2);write('player_py',200,2)
   put('SRAM',sym['shots'],bytes(12));positions=[]
   for _ in range(12):step(64);positions.append(read('player_px',2))
   assert all(x-y==[1,2,2,3][a] for x,y in zip(positions[2:],positions[3:])),(a,positions)
   report.setdefault('speeds',[]).append([a,positions[2]-positions[3]])
   write('player_px',240,2);write('player_py',200,2);positions=[]
   for _ in range(8):step(64|16);positions.append((read('player_px',2),read('player_py',2)))
   speed=[1,1,1,2][a]
   assert all((x[0]-y[0],x[1]-y[1])==(speed,speed) for x,y in zip(positions[2:],positions[3:])),(a,positions)
   report.setdefault('diagonal_speeds',[]).append([a,speed])
   api.command('SET_INPUT 0 0 10');step()
   print('Verified class',a,flush=True)
  damaged=bytearray(heroes);damaged[100]^=1;(d/'HEROES.DAT').write_bytes(damaged)
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_error_ready')
  assert read('s240_error')==16 and read('s240_enabled')==2
  (d/'HEROES.DAT').write_bytes(heroes);report['corrupt_character_error']=True
  report['passed']=True
 except Exception as exc:report['error']=repr(exc);raise
 finally:
  (d/'report.json').write_text(json.dumps(report,indent=2))
  if api:api.close()
  proc.terminate();proc.wait();log.close()
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()
