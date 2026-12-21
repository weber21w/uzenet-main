"""Use the AVR compiler to expose test offsets without assuming host alignment."""
import json,os,struct,subprocess
from pathlib import Path
from avr_toolchain import directory
R=Path(__file__).resolve().parents[1];O=Path(os.environ.get('SFA2_NET_TEST_OUT',R/'build/gen-cue-code'));O.mkdir(exist_ok=True)
tool=Path(directory(R));suffix='.exe' if os.name=='nt' else ''
fields=['sizeof(Game)','offsetof(Game,super)','offsetof(Game,fighter)','sizeof(Fighter)','offsetof(Fighter,hp)','offsetof(Fighter,age)']
source=O/'gen-test-layout.c';source.write_text('#include <stddef.h>\n#include "game.h"\nconst unsigned short offsets[]={'+','.join(fields)+'};\n')
obj=O/'gen-test-layout.o';binary=O/'gen-test-layout.bin'
subprocess.run([str(tool/('avr-gcc'+suffix)),'-std=gnu99','-mmcu=atmega644','-Os','-DF_CPU=28636360UL','-DVIDEO_MODE=0','-DSFA2_HEIGHT=128','-DVIDEO_MODE_PATH='+str(R/'fifo_display').replace('\\','/'),'-I'+str(R.parents[1]/'kernel'),'-I'+str(R/'fifo_display'),'-I'+str(O),'-I'+str(R/'build/gen-cue-assets'),'-c',str(source),'-o',str(obj)],check=True)
subprocess.run([str(tool/('avr-objcopy'+suffix)),'-j','.rodata','-O','binary',str(obj),str(binary)],check=True)
values=struct.unpack('<6H',binary.read_bytes());report=dict(zip(['game_bytes','super_offset','fighter_offset','fighter_bytes','hp_offset','age_offset'],values))
(O/'gen-test-layout.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
