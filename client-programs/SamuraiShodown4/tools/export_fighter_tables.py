"""Pack generated NORMAL_STORAGE arrays into a shared SPI table bank.
Native builds retain the source arrays. AVR array addresses are 16-bit bank
references, consumed only by NormalRead, never dereferenced as SRAM pointers.
The native serializer uses AVR's byte alignment and verifies sizes in the build.
"""
import re,json,subprocess,hashlib
from pathlib import Path
from game_resources import output_dir
R=Path(__file__).resolve().parents[1];O=output_dir()
PAT=re.compile(r'static const\s+(\w+)\s+(\w+)(\s*(?:\[[^\]]*\])+)\s+NORMAL_STORAGE\s*=\s*\{.*?\};',re.S)
def generate():
 headers=[];tables=[]
 for p in sorted((R/'fifo_display').glob('*data.h')):
  s=p.read_text()
  # Remove our generated wrappers before a repeat build.
  s=re.sub(r'/\* SPI_TABLE_BEGIN \*/.*?#else\n(.*?)\n#endif /\* SPI_TABLE_END \*/',r'\1',s,flags=re.S)
  found=list(PAT.finditer(s))
  if found:headers.append((p,s,found));tables.extend((m[1],m[2],m[3].strip()) for m in found)
 source='#include <stdio.h>\n#include "game.h"\n#include "super_moves.h"\n#include "idle_data.h"\n#include "juggle_data.h"\n#include "cancel_data.h"\nint main(void){FILE *f=fopen("build/audio-fifo/fighter-tables.bin","wb");if(!f)return 1;unsigned offset=32;unsigned char pad[32]={0};fwrite(pad,1,32,f);\n'
 for typ,name,dims in tables:
  source+=f'printf("{name} %u %u %u\\n",offset,(unsigned)sizeof({name}),(unsigned)sizeof({name}[0]));fwrite({name},1,sizeof({name}),f);offset+=sizeof({name});\n'
 source+='fclose(f);return offset>=65504;}\n'
 source=source.replace('build/audio-fifo/fighter-tables.bin',str(O/'fighter-tables.bin').replace('\\','/'))
 serializer=O/'serialize-fighter-tables.c';program=O/'serialize-fighter-tables.exe'
 serializer.write_text(source)
 subprocess.run(['gcc','-std=c99','-O2','-fpack-struct=1','-I'+str(R/'fifo_display'),str(serializer),'-o',str(program)],check=True)
 result=subprocess.check_output([str(program)],cwd=R,text=True)
 entries={}
 for line in result.splitlines():
  n,a,b,c=line.split();entries[n]=dict(offset=int(a),bytes=int(b),element_bytes=int(c))
 (O/'fighter_table_refs.h').write_text('#ifndef FIGHTER_TABLE_REFS_H\n#define FIGHTER_TABLE_REFS_H\n'+''.join(f'#define FT_{n} {v["offset"]}U\n' for n,v in entries.items())+'#endif\n')
 for p,s,found in headers:
  def replace(m):
   typ,name,dims=m[1],m[2],m[3].strip();v=entries[name]
   if dims.startswith('[]'):dims='['+str(v['bytes']//v['element_bytes'])+']'+dims[2:]
   return '/* SPI_TABLE_BEGIN */\n#ifdef __AVR__\n#include "fighter_table_refs.h"\n#define '+name+' (*(const '+typ+' (*)'+dims+')FT_'+name+')\ntypedef char FT_size_'+name+'[sizeof('+name+')=='+str(v['bytes'])+'?1:-1];\n#else\n'+m[0]+'\n#endif /* SPI_TABLE_END */'
  p.write_text(PAT.sub(replace,s))
 raw=(O/'fighter-tables.bin').read_bytes();raw+=bytes((-len(raw))%32+32)
 (O/'fighter-tables.bin').write_bytes(raw)
 (O/'fighter-tables.json').write_text(json.dumps(dict(tables=entries,bytes=len(raw),sha256=hashlib.sha256(raw).hexdigest()),indent=2))
 return raw,entries
if __name__=='__main__':b,e=generate();print(len(e),'tables',len(b),'bytes')
