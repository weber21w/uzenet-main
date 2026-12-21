"""Isolated MAP0 network build. Every deployment is one packrom dependency UZE."""
from pathlib import Path
import subprocess,struct,zlib,json,hashlib
R=Path(__file__).resolve().parents[1]
TC='/home/datastream/toolchains/avr-gcc-7.3/bin/'
out=R/'build/network-flow-candidate';out.mkdir(exist_ok=True)
for edition,adpcm,name in [('ex',1,'MGABMB4X.UZE')]:
 work=R/('.network-flow-'+edition);work.mkdir(exist_ok=True)
 with (work/'build.log').open('w')as log:
  subprocess.run(['make','-f',R/'default/Makefile',f'AVR_BIN={TC}',f'ADPCM={adpcm}','MAP=0','MB_NET_TEST=1','DEMO_OPTIONS=-DMAP=0 -DMB_NET_PROFILE=1 -DMB_NET_PIPELINE=1','MegaBomber.elf'],cwd=work,stdout=log,stderr=subprocess.STDOUT,check=True)
 subprocess.run([TC+'avr-objcopy','-O','binary','-R','.eeprom',work/'MegaBomber.elf',out/(edition+'.bin')],check=True)
 program=(out/(edition+'.bin')).read_bytes();assert len(program)<=61440
 original=(R/'build/ready-lobby'/name).read_bytes();header=bytearray(original[61952:61952+512])
 struct.pack_into('<I',header,8,len(program));struct.pack_into('<I',header,334,zlib.crc32(program));struct.pack_into('<I',header,405,0)
 (out/(edition+'.dat')).write_bytes(header+program.ljust(61440,b'\xff')+original[2*61952:])
 (out/(edition+'-parent.uze')).write_bytes(original[:61952])
 properties=out/(edition+'.properties');properties.write_text(f'name=MegaBomber Network Candidate\nauthor=LEE WEBER\nyear=2026\nesp8266=default\nspiram=64\ndependency={edition}.dat\n')
 subprocess.run([R.parent.parent/'bin/packrom',edition+'-parent.uze',name,properties.name],cwd=out,check=True)
 print(edition,len(program),hashlib.sha256((out/name).read_bytes()).hexdigest())
