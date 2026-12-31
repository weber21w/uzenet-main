#!/usr/bin/env python3
"""Build a namespaced ESP8266 gameplay archive; never modifies/flashes firmware."""
import argparse,json,os,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def run(a):return subprocess.check_output(list(map(str,a)),text=True)
def main():
 p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);p.add_argument('--compiler-prefix',default=os.environ.get('XTENSA_PREFIX','xtensa-lx106-elf-'));a=p.parse_args();out=a.build.resolve();prefix=a.compiler_prefix
 cp=ROOT/'vendor/coproc';native=ROOT/'src/native';obj=out/'nhl94-profile-raw.o';final=out/'nhl94-profile.o';archive=out/'libnhl94_native.a'
 flags=['-std=c11','-Os','-fwrapv','-fno-common','-mlongcalls','-mtext-section-literals','-ffunction-sections','-fdata-sections','-fstack-usage','-I'+str(cp/'include'),'-I'+str(native),'-I'+str(out)]
 run([prefix+'gcc',*flags,'-c',ROOT/'firmware/nhl94_native.c','-o',obj])
 names=[]
 for row in run([prefix+'nm','-g','--defined-only',obj]).splitlines():
  symbol=row.split()[-1]
  if symbol!='nhl94_native_step':names.append(symbol)
 rename=out/'native-symbols.txt';rename.write_text(''.join(n+' nhl94_impl_'+n+'\n' for n in names))
 sections=[];rodata_bytes=0
 for row in run([prefix+'objdump','-h',obj]).splitlines():
  fields=row.split()
  if len(fields)>2 and fields[1].startswith('.rodata'):
   rodata_bytes+=int(fields[2],16);sections+=['--rename-section',fields[1]+'=.data.nhl94'+fields[1]+',alloc,load,data,contents']
 # The ~1 KiB of byte/word lookup constants lives in DRAM: avoid the
 # ESP8266 flash byte-load exception path in the hottest memory lookups.
 run([prefix+'objcopy','--redefine-syms='+str(rename),*sections,obj,final]);run([prefix+'ar','rcsD',archive,final])
 sizes=run([prefix+'size',final]);(out/'native-profile-size.txt').write_text(sizes)
 print(sizes,end='')
 (out/'native-compile.json').write_text(json.dumps(dict(compiled=True,architecture='xtensa-lx106',archive=archive.name,symbols_prefixed=len(names),lookup_constants_dram_bytes=rodata_bytes,firmware_linked=False,hardware_tested=False),indent=2)+'\n')
if __name__=='__main__':main()
