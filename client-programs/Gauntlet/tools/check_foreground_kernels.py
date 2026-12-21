"""Verify optimized foreground assembly against bytewise reference operations."""
import hashlib,json,shutil,socket,subprocess,time,re,sys,os
import check_emulator
from check_emulator import Api,ROOT,OUT

def main():
 global OUT
 if '--firmware-dir' in sys.argv:
  OUT=ROOT/sys.argv[sys.argv.index('--firmware-dir')+1];check_emulator.OUT=OUT
 d=ROOT/'build/foreground-kernel-check';d.mkdir(exist_ok=True)
 shutil.copy2(OUT/'GAUNT128.UZE',d/'GAUNT128.UZE')
 for p in OUT.glob('*.DAT'):
  target=d/p.name
  if target.exists() and not os.path.samefile(p,target):target.unlink()
  if not target.exists():os.link(p,target)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(ROOT/'default/cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
 api=None;report={'passed':False,'sha256':hashlib.sha256((d/'GAUNT128.UZE').read_bytes()).hexdigest(),'calls':{}}
 try:
  for _ in range(100):
   try:api=Api(port);break
   except OSError:time.sleep(.1)
  assert api
  sym={v[2]:int(v[0],16) for l in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=l.split())==3}
  def run(pc):api.command(f'RUN_TO {pc}');api.wait()
  names=['ReadDescriptors','ReadTile','ExpandSpriteTile']+[n for n in ('ComposeHeroRow','PairLut','CopySpriteTile','StampRows','MoveDescriptors','ProjectileRowMask','RestoreSpriteCells','NesCachePair') if n in sym]
  if '--only' in sys.argv:names=[sys.argv[sys.argv.index('--only')+1]]
  for name in names:
   api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix())
   cases=52 if name=='RestoreSpriteCells' else 2048 if name=='ProjectileRowMask' else 512 if name=="ComposeHeroRow" else 16 if name=="ReadDescriptors" else 32
   if name=='ProjectileRowMask':api.command('SET_INPUT 0 256 1000000')
   if name=='MoveDescriptors':run(sym['gauntlet_frame_ready']//2)
   for case in range(cases):
    if name=='MoveDescriptors':
     camera=(int.from_bytes(api.memory('SRAM',sym['s240_x'],2),'little')+16)&511
     api.command(f'WRITE_MEM SRAM {sym["s240_x"]&4095} {camera&255} {camera>>8}')
    run(sym[name]//2)
    before=api.command('READ_REGS');r=before['regs'];word=lambda i:r[i]|r[i+1]<<8
    ret=int.from_bytes(api.memory('SRAM',before['sp']+1,2),'big')
    region='SRAM'
    if name=='NesCachePair':
     address=65536+word(24);cache=word(22);load=r[20]
     raw=api.memory('SRAM',cache,320)
     if load:
      dst=cache;n=320;expected=bytearray(raw);data=api.memory('SPIRAM',address,128)
      expected[:64]=data[:64];expected[256:]=data[64:]
     else:
      region='SPIRAM';dst=address-1;n=130;expected=bytearray(api.memory(region,dst,n))
      expected[1:129]=raw[:64]+raw[256:]
    elif name=='RestoreSpriteCells':
     actual_count=r[22];actual_cells=api.memory('SRAM',word(24),(actual_count*12+7)//8)
     count=1+case%26
     cells=[((case*7+i*11)%31)|(((case+i*3)%25)<<5)|(((case//2+i)%4)<<10) for i in range(count)]
     raw=sum(cell<<(i*12) for i,cell in enumerate(cells)).to_bytes((count*12+7)//8,'little')
     dst=word(24);n=len(raw);expected=raw
     api.command(f'WRITE_MEM SRAM {dst} '+' '.join(map(str,raw)))
     api.command(f'WRITE_REG R22 {count}')
     table=api.memory('FLASH',sym['s240_map_rows'],50)
     rows=[int.from_bytes(table[i:i+2],'little') for i in range(0,50,2)]
     expected_rows={addr:bytearray(api.memory('SRAM',addr,31)) for addr in rows}
     restored_rows={addr:bytearray(row) for addr,row in expected_rows.items()}
     packed=int.from_bytes(actual_cells,'little')
     for i in range(actual_count):
      cell=(packed>>(i*12))&4095
      restored_rows[rows[(cell>>5)&31]][cell&31]=(sym['s240_lut']>>8&255)+(cell>>10)
     for cell in cells:expected_rows[rows[(cell>>5)&31]][cell&31]=(sym['s240_lut']>>8&255)+(cell>>10)
    elif name=='ProjectileRowMask':
     fx=case&7;bits=case>>3
     raw=bytes((((1+i)&15) if bits&(1<<(i*2+1)) else 0)|(((15-i) if bits&(1<<(i*2)) else 0)<<4) for i in range(4))
     api.command(f'WRITE_REG R22 {fx}')
     api.command(f'WRITE_MEM SRAM {word(24)} '+' '.join(map(str,raw)))
     expected_mask=0
     for x in range(8):
      if bits&(1<<x):expected_mask |= 1<<((x+fx)//8)
     dst=word(24);n=4;expected=raw
    elif name=='StampRows':
     width,mirror=((2,0),(2,2),(4,0),(4,2),(4,4))[case%5]
     dst=0xff80 if case%2 else 16384+case*134;n=7*134+132;region='SPIRAM'
     raw=api.memory('SRAM',word(20),32);expected=bytearray(api.memory(region,dst,n))
     for y in range(8):
      line=raw[y*2:y*2+2]+raw[16+y*2:18+y*2]
      expected[y*134:y*134+width]=line[:width]
      expected[y*134+128:y*134+128+mirror]=line[:mirror]
     for reg,value in ((22,dst&255),(23,dst>>8&255),(24,dst>>16),(25,0),(18,width),(16,mirror)):
      api.command(f'WRITE_REG R{reg} {value}');r[reg]=value
    elif name=='MoveDescriptors':
     n=r[20];assert n in (30,31)
     base=word(24);src=base+(1 if case%3==0 else -1 if case%3==1 else 0)
     n=30+(case&1);api.command(f'WRITE_REG R20 {n}')
     api.command(f'WRITE_REG R22 {src&255}');api.command(f'WRITE_REG R23 {src>>8}')
     dst=min(base,src);span=n+abs(base-src)
     raw=bytes((i*31+case)&255 for i in range(span))
     api.command(f'WRITE_MEM SRAM {dst} '+' '.join(map(str,raw)))
     expected=bytearray(raw);expected[base-dst:base-dst+n]=raw[src-dst:src-dst+n]
     n=span
    elif name=='ReadDescriptors':
     dst=word(22);n=r[20];expected=bytes((v&3)+(sym['s240_lut']>>8&255) for v in api.memory('SPIRAM',word(24),n))
    elif name=='ReadTile':
     # Cover every tile reference across the sampled calls, including page edges.
     ref=(case*17)&255;api.command(f'WRITE_REG R24 {ref}')
     dst=word(22);n=16;lut=api.memory('FLASH',word(20),256)
     expected=bytes(lut[v] for v in api.memory('SPIRAM',32+ref*16,16))
    elif name=='PairLut':
     dst=word(24);n=257;pool=api.memory('SRAM',word(22),16)
     expected=bytearray()
     for i in range(16):
      expected.append(pool[i])
      for j in range(i+1,16):expected.extend((pool[i],pool[j]))
     expected.append(pool[0])
    elif name=='CopySpriteTile':
     dst=word(22);n=7*256+4;raw=api.memory('SRAM',word(24),n)
     expected=bytearray(api.memory('SRAM',dst,n))
     for y in range(8):expected[y*256:y*256+4]=raw[y*256:y*256+4]
    elif name=='ComposeHeroRow':
     # Exercise all sub-tile offsets, transparency, clipping and hurt colors.
     fx=case%8;flash=((case//8)%16)|128 if case&256 else 0;pairs=4 if case&128 else 8
     api.command(f'WRITE_REG R14 {pairs}');r[14]=pairs
     api.command(f'WRITE_REG R18 {fx}');api.command(f'WRITE_REG R16 {flash}')
     r[16]=flash
     raw=bytes(((case*29+i*71)&255) if case<128 else (0,15,240,255)[(case+i)%4] for i in range(8))
     slots=bytes((254+(case&1) if (case//32+i)%4==0 else (case+i*11)%26) for i in range(3))
     api.command(f'WRITE_MEM SRAM {word(24)} '+' '.join(map(str,raw)))
     api.command(f'WRITE_MEM SRAM {word(22)} '+' '.join(map(str,slots)))
     dst=word(20);n=104;expected=bytearray(api.memory('SRAM',dst,n))
     decode=api.memory('FLASH',sym['pair_decode'],256)
     encode=bytes(map(int,re.search(r'pair_encode\[256\] PROGMEM=\{([^}]+)',(ROOT/'player_codec.h').read_text()).group(1).split(',')))
     for x in range(pairs*2):
      color=(raw[x//2]>>(0 if x&1 else 4))&15
      xx=x+fx;slot=slots[xx//8]
      if not color or slot>=254:continue
      at=slot*4+(xx%8)//2;bg=decode[expected[at]];color=(flash&15) if flash else color
      expected[at]=encode[((bg&240)|color) if xx&1 else ((bg&15)|(color<<4))]
    else:
     dst=word(20);n=7*256+4;raw=api.memory('SRAM',word(24),16);lut=api.memory('SRAM',word(22),16)
     expected=bytearray(api.memory('SRAM',dst,n))
     for y in range(8):
      expected[y*256:y*256+4]=bytes(lut[v] for b in raw[y*2:y*2+2] for v in (b>>4,b&15))
    run(ret);after=api.command('READ_REGS')
    if name=='RestoreSpriteCells':
     for address,row in expected_rows.items():assert api.memory('SRAM',address,31)==row,(name,case,'descriptor mismatch',address)
    if name=='ProjectileRowMask':assert after['regs'][24]==expected_mask,(name,case,'occupancy mask')
    assert api.memory(region,dst,n)==expected,(name,case,'pixel mismatch')
    assert after['regs'][1]==0 and after['sp']==before['sp']+2,(name,case,'ABI stack/zero')
    assert all(after['regs'][i]==r[i] for i in (*range(2,18),28,29)),(name,case,'callee-saved register')
    if name=='RestoreSpriteCells':
     # Resume the real frame with its real sprites restored. Synthetic cells
     # must not leave stale sprite descriptors that prevent later allocations.
     for address,row in restored_rows.items():api.command(f'WRITE_MEM SRAM {address} '+' '.join(map(str,row)))
     api.command(f'WRITE_MEM SRAM {dst} '+' '.join(map(str,actual_cells)))
   report['calls'][name]=cases
   print(name,cases,'passed',flush=True)
  if '--only' in sys.argv:
   report['passed']=True
   return
  # Fresh gameplay discards the deliberate tile-ref substitutions above.
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix())
  run(sym['gauntlet_frame_ready']//2)
  seq=list(map(int,re.search(r'pair_sequence\[257\].*?=\{([^}]+)',(ROOT/'player_codec.h').read_text()).group(1).split(',')))
  pool=api.memory('SPIRAM',126912+64,16);palette=bytes(pool[i] for i in seq)
  codec=json.loads((ROOT/'tools/codec.json').read_text())['s240_bg_encode']
  for frame in range(64):
   assert api.memory('SRAM',sym['s240_pair_lut'],257)==palette,('palette reconstruction',frame)
   if frame in (0,16,32,63):
    refs=api.memory('SPIRAM',4128,3840);tiles=api.memory('SPIRAM',32,4096);pan=api.memory('SPIRAM',16384,480*134)
    for y in range(480):
     line=bytes(codec[tiles[refs[(y//8)*64+x]*16+(y%8)*2+b]] for x in range(64) for b in range(2))
     assert pan[y*134:y*134+128]==line,('panorama/map consistency',frame,y)
     assert pan[y*134+128:y*134+134]==line[:6],('panorama mirror',frame,y)
   api.command(f'SET_INPUT 0 {([128,32,64,16][frame//16])|(256 if frame%12<6 else 0)} 2')
   api.command('STEP_INTO');run(sym['gauntlet_frame_ready']//2)
  report['palette_frames']=64;report['panorama_snapshots']=4
  report['passed']=True
 finally:
  (d/'report.json').write_text(json.dumps(report,indent=2)+'\n')
  if api:api.close()
  proc.terminate();proc.wait();log.close()
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()
