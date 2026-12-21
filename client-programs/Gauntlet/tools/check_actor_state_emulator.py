"""Time full versus motion actor saves with real SPI and complete write oracles."""
import hashlib,json,shutil,socket,struct,subprocess,time,zlib
import check_emulator as em
from check_emulator import Api,ROOT,OUT

def capture(firmware,label,entry):
 folder=ROOT/'build/actor-state'/label;folder.mkdir(exist_ok=True)
 for n in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(firmware/n,folder/n)
 em.OUT=folder;sym={v[2]:int(v[0],16) for line in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
 rom=bytearray((folder/'GAUNT128.UZE').read_bytes());struct.pack_into('<HH',rom,512+sym['PlayerSpritesDraw'],0x940c,sym[entry]//2)
 n=struct.unpack_from('<I',rom,8)[0];struct.pack_into('<I',rom,334,zlib.crc32(rom[512:512+n]));(folder/'GAUNT128.UZE').write_bytes(rom)
 with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
 (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nResidentBootloader=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(folder/'emulator.log').open('w');proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(folder/'GAUNT128.UZE')],cwd=folder,startupinfo=startup,stdout=log,stderr=log);api=None
 try:
  for _ in range(200):
   try:api=Api(port);break
   except OSError:time.sleep(.1)
  assert api
  def write(region,a,b):
   for i in range(0,len(b),128):api.command(f'WRITE_MEM {region} {(a+i)&4095 if region=="SRAM" else a+i} '+' '.join(map(str,b[i:i+128])))
  def run(name):api.command(f'RUN_TO {sym[name]//2}');api.wait()
  run('PlayerSpritesDraw');api.command('STEP_INTO');run(entry)
  sp=api.command('READ_REGS')['sp'];source=sym['other']&65535
  rows=[]
  for slot,kind in zip((1,63,64,127),(0,18,22,26)):
   for changed in (False,True):
    record=struct.pack('<6BH',slot&63,255 if changed else 59,kind,7,129,255,0xabcd)
    y=(record[1]*4)&255;cache=(sym['s240_cache']&65535)+(slot&63)+(256 if slot&64 else 0)
    write('SRAM',source,record);write('SRAM',cache+1024,bytes([y^128 if changed else y]));write('SRAM',cache+1536,b'\xa5')
    write('SPIRAM',15808+slot,bytes([kind]));write('SPIRAM',97088+0x400+slot,bytes([kind]));write('SPIRAM',97088+0x500+slot,b'\xa5')
    expected=bytearray(api.memory('SPIRAM',0,131072));expected[96064+slot*8:96064+slot*8+8]=record
    if changed:expected[97088+0x500+slot]=y
    api.command(f'WRITE_MEM IO 93 {sp&255} {sp>>8}');write('SRAM',sp+1,(sym[entry]//2).to_bytes(2,'big'))
    for reg,v in ((24,slot),(22,source&255),(23,source>>8)):api.command(f'WRITE_REG R{reg} {v}')
    sreg=api.command('READ_REGS')['sreg'];api.command(f'WRITE_MEM IO 95 {sreg&127}')
    before=api.command('READ_REGS');globals_before=api.memory('SRAM',sym['__data_start'],sym['__bss_end']-sym['__data_start'])
    api.command('STEP_INTO');run(entry);after=api.command('READ_REGS')
    assert after['regs'][1]==0 and after['sp']==sp+2
    assert all(before['regs'][r]==after['regs'][r] for r in (*range(2,18),28,29))
    assert api.memory('SPIRAM',0,131072)==expected,(label,slot,changed,'SPI writes')
    assert api.memory('SRAM',source,8)==record
    assert api.memory('SRAM',cache+1024,1)==bytes([y])
    assert api.memory('SRAM',cache+1536,1)==bytes([0xcd if kind else 0])
    assert globals_before==api.memory('SRAM',sym['__data_start'],sym['__bss_end']-sym['__data_start'])
    rows.append(dict(slot=slot,changed_y=changed,cycles=after['cycle']-before['cycle']))
  return rows
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()

before=capture(ROOT/'build/actor-state/before','emulator-before','Put')
after=capture(OUT,'emulator-after','PutMotion')
saved=[a['cycles']-b['cycles'] for a,b in zip(before,after)]
r=dict(passed=True,cases=len(saved),before=before,after=after,cycles_saved=dict(min=min(saved),max=max(saved),average=sum(saved)/len(saved)),full_spi_oracle=True,unchanged_globals=True,return_abi=True)
(ROOT/'build/actor-state/emulator.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps({k:v for k,v in r.items() if k not in ('before','after')},indent=2))
