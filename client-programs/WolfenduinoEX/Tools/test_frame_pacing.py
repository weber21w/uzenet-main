"""Exercise the actual pacing function with elapsed fields and counter wrap."""
from pathlib import Path
import os,re,shutil,subprocess,tempfile
root=Path(__file__).resolve().parents[1]
source=(root/'Game/WolfAudio.c').read_text()
body=re.search(r'void WolfMusic_waitFramePaced\(uint16_t started, uint8_t frames\)\n\{.*?\n\}',source,re.S).group()
cc=shutil.which('gcc') or 'C:/MinGW/bin/gcc.exe'
harness='''#include <stdint.h>
#include <assert.h>
static uint16_t ticks, calls, pumps;
static uint16_t GetVsyncCounter(void) { return ticks; }
static void WolfAudio_service(void) { ticks++; calls++; }
static void WolfNetwork_pump(void) { pumps++; }
'''+body+'''
int main(void) {
 const uint16_t starts[] = {0, 42, 65534, 65535};
 for(unsigned i=0;i<4;i++) for(unsigned elapsed=0;elapsed<10;elapsed++) {
  ticks=starts[i]+elapsed; calls=pumps=0;
  WolfMusic_waitFramePaced(starts[i],2);
  assert(calls == (elapsed<2 ? 2-elapsed : 0));
  assert(pumps == calls);
 }
 ticks=65535; calls=0; WolfMusic_waitFramePaced(65535,120);
 assert(calls==120 && ticks==119);
 calls=0; WolfMusic_waitFramePaced(ticks,0); assert(calls==0);
 return 0;
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.c').write_text(harness)
 env=dict(os.environ);env['PATH']=str(Path(cc).parent)+os.pathsep+env.get('PATH','')
 subprocess.run([cc,'-std=c99',str(p/'test.c'),'-o',str(p/'test.exe')],check=True,env=env)
 subprocess.run([str(p/'test.exe')],check=True,env=env)
print('PASS: early/on-time/over-budget frames, counter wrap, splash and zero wait')
