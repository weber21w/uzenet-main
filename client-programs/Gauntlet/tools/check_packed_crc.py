"""A damaged literal must be rejected by the reconstructed whole-image CRC."""
import json,shutil,socket,struct,subprocess,time
import check_emulator as em
from check_emulator import Api,ROOT,OUT
from uze_assets import find

folder=ROOT/'build/level-compression/corrupt';folder.mkdir(exist_ok=True)
for name in ['GAUNT128.UZE','Gauntlet.sym']:shutil.copy2(OUT/name,folder/name)
data=bytearray((folder/'GAUNT128.UZE').read_bytes());_,base,size=find(data,'LVLCMP.DAT')
# Node IDs follow the loading index order, rather than source level numbers.
metadata=base+struct.unpack_from('<I',data,base+16)[0]
assert data[metadata]==1,'Corruption fixture expects one level-1 variant'
node=struct.unpack_from('<H',data,metadata+4)[0]
at=base+struct.unpack_from('<I',data,base+512+node*8+2)[0]
while True:
 command=data[at];at+=1;kind=command>>6;length=command&63
 if not length:length=struct.unpack_from('<H',data,at)[0];at+=2
 assert length
 if kind==0:break
 if kind==1:at+=1
 elif kind==2:at+=2
data[at]^=1;(folder/'GAUNT128.UZE').write_bytes(data)
em.OUT=folder;sym={v[2]:int(v[0],16) for l in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=l.split())==3}
with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
(folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nResidentBootloader=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
log=(folder/'emulator.log').open('w');proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(folder/'GAUNT128.UZE')],cwd=folder,startupinfo=startup,stdout=log,stderr=log);api=None
try:
 for _ in range(200):
  try:api=Api(port);break
  except OSError:time.sleep(.1)
 assert api
 api.command(f'RUN_TO {sym["gauntlet_error_ready"]//2}');api.wait()
 assert api.memory('SRAM',sym['s240_error'],1)==b'\5','Corrupt image did not report level data error'
 assert api.memory('SRAM',sym['render_lines_count'],1)==b'\10'
 assert api.memory('SRAM',sym['gauntlet_ready'],1)==b'\0'
 r=dict(passed=True,damaged_literal_at=at-base,reported_error=5,play_did_not_resume=True)
 (ROOT/'build/level-compression/corrupt.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
finally:
 if api:api.close()
 if proc.poll() is None:proc.terminate()
 proc.wait();log.close()
