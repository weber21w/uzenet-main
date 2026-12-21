"""Execute the shipped join assembly with real SPI transfers in CUzeBox.

Uses one isolated cartridge/config and the existing default/cuzebox.exe.
The isolated test cartridge replaces its frame-ready breakpoint with ICALL.
"""
from pathlib import Path
import json,shutil,socket,subprocess,time,struct,zlib
import check_emulator as em
from level_compression import crc16

ROOT=em.ROOT;LIVE=ROOT/'default';OUT=ROOT/'build/join-compression/codec-avr'
REGIONS=((4128,7680),(11840,4224),(80704,16384),(97088,2048),(120000,256))

def main():
 OUT.mkdir(exist_ok=True)
 for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(LIVE/name,OUT/name)
 em.OUT=OUT
 sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
 image=bytearray((OUT/'GAUNT128.UZE').read_bytes());entry=sym['gauntlet_frame_ready']
 image[512+entry:516+entry]=bytes((9,149,254,207)) # ICALL; RJMP -2
 size=struct.unpack_from('<I',image,8)[0]
 struct.pack_into('<I',image,334,zlib.crc32(image[512:512+size]))
 (OUT/'GAUNT128.UZE').write_bytes(image)
 with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
 (OUT/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nResidentBootloader=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(OUT/'emulator.log').open('w');proc=subprocess.Popen([str(LIVE/'cuzebox.exe'),str(OUT/'GAUNT128.UZE')],cwd=OUT,startupinfo=startup,stdout=log,stderr=log);api=None
 try:
  for _ in range(200):
   try:api=em.Api(port);break
   except OSError:time.sleep(.1)
  assert api
  api.command(f'RUN_TO {sym["gauntlet_frame_ready"]//2}');api.wait()
  assert api.memory('SRAM',sym['s240_error'],1)==b'\0'
  def write(region,at,data):
   commands=[f'WRITE_MEM {region} {(at+i)&4095 if region=="SRAM" else at+i} '+' '.join(map(str,data[i:i+128])) for i in range(0,len(data),128)]
   for i in range(0,len(commands),8):api.commands(commands[i:i+8])
  pc=api.command('READ_REGS')['pc'];sp=api.command('READ_REGS')['sp'];first=True
  def call(name,value=0):
   nonlocal first
   if not first:api.command('STEP_INTO') # RJMP from the stop back to CALL.
   first=False
   address=sym[name]//2
   api.command(f'WRITE_REG R30 {address&255}');api.command(f'WRITE_REG R31 {address>>8}')
   api.command(f'WRITE_REG R24 {value&255}');api.command(f'WRITE_REG R25 {value>>8}')
   before=api.command('READ_REGS')
   api.command('STEP_INTO');api.command(f'RUN_TO {pc+1}');api.wait()
   after=api.command('READ_REGS')
   assert after['sp']==sp and after['regs'][1]==0,(name,after)
   assert all(before['regs'][r]==after['regs'][r] for r in (*range(2,18),28,29)),name
   return after['regs'][24]|after['regs'][25]<<8
  def snapshot():return b''.join(api.memory('SPIRAM',a,n) for a,n in REGIONS)
  def putstate(data):
   offset=0
   for a,n in REGIONS:write('SPIRAM',a,data[offset:offset+n]);offset+=n
  call('Blank');call('MonstersSave');live=snapshot();assert call('JoinBaseline')&255
  assert snapshot()==live,'Baseline overwrote live world'
  baseline=api.memory('SPIRAM',16384,30592)
  level=api.memory('SRAM',sym['gauntlet_level'],1)
  asset=api.memory('SRAM',sym['gauntlet_asset_crc'],2)
  rows=[]
  for label,wanted in [('live',live),('unchanged',baseline),('dense',bytes(b^0xa5 for b in baseline))]:
   putstate(wanted);size=call('JoinCodec',0)
   expected=bytearray(16)
   for offset in range(0,30592,32):
    if wanted[offset:offset+32]!=baseline[offset:offset+32]:expected+=offset.to_bytes(2,'little')+wanted[offset:offset+32]
   expected+=b'\xff\xff';expected+=bytes((-len(expected))%16)
   checksum=crc16(wanted)
   expected[:11]=b'GND3'+level+asset+len(expected).to_bytes(2,'little')+checksum.to_bytes(2,'little')
   assert size==len(expected),(label,size,len(expected))
   assert api.memory('SPIRAM',46976,size)==expected,label
   write('SRAM',sym['local_input']+2,checksum.to_bytes(2,'little')+size.to_bytes(2,'little'))
   putstate(bytes([0x5c])*30592)
   assert call('JoinCodec',1)==1,label
   assert snapshot()==wanted,label
   write('SRAM',sym['local_input']+2,(checksum^1).to_bytes(2,'little'))
   assert call('JoinCodec',1)==0,'Bad full-state CRC accepted'
   rows.append(dict(case=label,bytes=size));print(rows[-1],flush=True)
  report=dict(passed=True,production_avr_assembly=True,baseline_preserves_live_state=True,full_spi_bank_boundary=True,cases=rows)
  (OUT.parent/'codec-avr.json').write_text(json.dumps(report,indent=2)+'\n')
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close()

if __name__=='__main__':main()
