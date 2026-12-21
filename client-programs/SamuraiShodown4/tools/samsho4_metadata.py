"""Serialize generated AVR combat constants into a preloaded, byte-exact SPI bank."""
import hashlib,json,re,struct,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def pack(out):
 out=Path(out);names=[]
 for header in (out/'samsho4_combat_data.h',out/'samsho4_sound.h',out/'samsho4_cpu_recovery.h',out/'samsho4_reactions.h',
                ROOT/'fifo_display/samsho4_frontend_tables.h'):
  if not header.exists():continue
  names+=re.findall(r'static const \w+ (ss4_\w+)\[[^;]*?\bFLASH\s*=',header.read_text())
 assert len(names)==len(set(names)) and names
 code='#include "'+str(ROOT/'fifo_display/game.c')+'"\n#include <stdio.h>\nint main(void){uint32_t n;\n'
 for name in names:code+='n=sizeof '+name+';fwrite(&n,4,1,stdout);fwrite('+name+',1,n,stdout);\n'
 code+='return 0;}\n';src=out/'metadata-dump.c';exe=out/'test-metadata-dump';src.write_text(code)
 subprocess.run(['gcc','-Os','-std=gnu99','-fpack-struct=1','-ffunction-sections','-fdata-sections','-DSAMSHO4_BUILD=1','-I'+str(out),str(src),'-Wl,--gc-sections','-o',str(exe)],check=True)
 raw=subprocess.check_output([str(exe)]);position=0;blob=bytearray();entries=[];defines=['/* Native generated arrays remain the independent reference. AVR addresses index the SPI metadata bank. */']
 for name in names:
  size=struct.unpack_from('<I',raw,position)[0];position+=4;value=raw[position:position+size];position+=size;assert len(value)==size
  offset=len(blob);blob.extend(value);entries.append(dict(name=name,offset=offset,bytes=size,sha256=hashlib.sha256(value).hexdigest()))
  defines.append(f'#define {name} (*(const __typeof__({name}) *){offset})')
 assert position==len(raw) and len(blob)<65536
 (out/'samsho4-metadata.bin').write_bytes(blob);(out/'samsho4_metadata.h').write_text('\n'.join(defines)+'\n')
 report=dict(passed=True,bytes=len(blob),entries=entries,sha256=hashlib.sha256(blob).hexdigest())
 (out/'metadata-export-checks.json').write_text(json.dumps(report,indent=2)+'\n');print('Serialized',len(entries),'tables,',len(blob),'bytes',flush=True);return bytes(blob)
