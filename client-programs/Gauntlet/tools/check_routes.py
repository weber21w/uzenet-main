"""CUzeBox route rendering, cumulative paths, inventory and error handling."""
import json,socket,subprocess,time,shutil,struct
from PIL import Image
from check_emulator import Api,ROOT,OUT
from export_frontend import table

def expected(source,destination,history):
 archive=(OUT/'ROUTES.DAT').read_bytes();count=int.from_bytes(archive[8:10],'little')
 records=[archive[46+i*4:50+i*4] for i in range(count)]
 _,_,edge,group=next(r for r in records if r[:2]==bytes([source,destination]))
 offset,size=struct.unpack_from('<IH',archive,16+group*6);data=bytearray(archive[offset:offset+size])
 if edge<128:history[edge>>3]|=1<<(edge&7)
 count=int.from_bytes(data[17077:17079],'little');address=17079
 for _ in range(count):
  cell,n=struct.unpack_from('<HB',data,address);address+=3
  ids=data[address:address+n];address+=n
  choice=sum(1<<i for i,edge in enumerate(ids) if history[edge>>3]&(1<<(edge&7)))
  tile=data[address+choice*17:address+choice*17+17];address+=17<<n
  y,x=divmod(cell,30);data[1297+y*31+x]=tile[0]
  for row in range(8):data[3189+(y*8+row)*62+x*2:3191+(y*8+row)*62+x*2]=tile[1+row*2:3+row*2]
 return data

def pixels(data):
 codec=json.loads((ROOT/'tools/codec.json').read_text())['s240_bg_encode'];inverse={v:i for i,v in enumerate(codec)}
 pairs=table((ROOT/'player_codec.h').read_text(),'pair_encode');pair_inverse={v:i for i,v in enumerate(pairs)}
 output=bytearray()
 for y in range(224):
  for x in range(240):
   desc=data[1297+(y//8)*31+x//8]
   if desc>=96:
    slot=(desc-96)//4;encoded=data[2165+(y%8)*128+slot*4+(x%8)//2]
    color=(pair_inverse[encoded]>>(4 if x%2==0 else 0))&15
    output.append(data[1040+pairs[color*17]])
   else:
    encoded=data[3189+y*62+x//4//2*2+(x//4)%2]
    color=(inverse[encoded]>>(6-(x%4)*2))&3
    output.append(data[16+(desc-1)*256+codec[color*85]])
 return output

def main():
 d=ROOT/'build/route-check';d.mkdir(exist_ok=True)
 for pattern in ('*.exe','*.dll','GAUNT128.UZE','LVL*.DAT','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):shutil.copy2(p,d/p.name)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nDisplayGameOnly=1\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(d/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
 api=None;report={'passed':False};history=bytearray(16)
 try:
  deadline=time.monotonic()+20
  while api is None:
   try:api=Api(port)
   except OSError:
    if time.monotonic()>deadline:raise
    time.sleep(.1)
  sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def write(n,v,z=1):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v.to_bytes(z,'little'))))
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_frame_ready')
  write('player_health',777,2);write('player_keys',3);write('player_treasure',19,2)
  cases=[(0,1),(1,2),(0,4),(19,20),(41,42),(62,63),(78,79)]
  for source,destination in cases:
   write('gauntlet_level',source);write('gauntlet_level_request',destination);write('player_transition',1)
   api.command('SET_INPUT 0 0 1000');api.command('STEP_INTO');run('gauntlet_route_ready')
   assert not read('s240_error') and read('render_lines_count')==224 and not read('player_enabled')
   data=expected(source,destination,history)
   assert api.memory('SPIRAM',120240,16)==history
   assert api.memory('SPIRAM',1297,868)==data[1297:2165]
   assert api.memory('SPIRAM',3189,13888)==data[3189:17077]
   api.frames(3);path=d/f'{source:03d}-{destination:03d}.png';api.screenshot(path)
   im=Image.open(path).convert('RGB');want=pixels(data);bad=[]
   for y in range(224):
    for x in range(240):
     c=want[y*240+x];rgb=((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85)
     if im.getpixel((8+int(((x+.5)*6-2)*624/1440),21+y))!=rgb:bad.append((x,y))
   assert not bad,(source,destination,len(bad),bad[:5])
   if source==0 and destination==1:
    from export_frontend import dac
    nes=list(map(dac,Image.open(ROOT/'build/routes/M000001.png').convert('RGB').crop((8,0,248,224)).getdata()))
    assert want==bytearray(nes),('NES map pixels',sum(a!=b for a,b in zip(want,nes)))
   api.command('SET_INPUT 0 256 5');run('gauntlet_level_loaded');run('gauntlet_frame_ready')
   assert read('gauntlet_level')==destination and read('player_health',2)==777 and read('player_keys')==3 and read('player_treasure',2)==19
   assert not read('s240_missed')
  report.update(passed=True,routes=cases,pixels_verified=len(cases)*240*224,history=history.hex(),inventory_preserved=True)
 finally:
  (d/'report.json').write_text(json.dumps(report,indent=2))
  if api:api.close()
  proc.terminate();proc.wait();log.close()
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()
