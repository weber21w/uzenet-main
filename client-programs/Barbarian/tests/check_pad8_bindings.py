"""Check every physical input word against the generated B/Y game adapter."""
from pathlib import Path
import hashlib,json,re,subprocess,tempfile
R=Path(__file__).resolve().parents[1]
s=(R/'default/sfa/game.inc').read_text()
fn=re.search(r'static u16 BarbarianPadFromJoy\(u16 joy\)\{.*?\n\}',s,re.S)[0]
defines='\n'.join(re.findall(r'^#define BARB_PAD_.*$',(R/'Barbarian.h').read_text(),re.M))
code='#include <stdint.h>\n#include <assert.h>\ntypedef uint16_t u16;\n#define BTN_B 1\n#define BTN_Y 2\n#define BTN_START 8\n#define BTN_SELECT 4\n'+defines+'\n'+fn+'''
int main(void){
 for(unsigned joy=0;joy<65536;joy++){
  unsigned wanted=((joy>>4)&15)|((joy&3)?16:0)|((joy&8)?32:0)|((joy&4)?64:0);
  assert(BarbarianPadFromJoy(joy)==wanted);
 }
 assert(BarbarianPadFromJoy(1)==BarbarianPadFromJoy(2));
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'bindings.c';p.write_text(code);exe=Path(d)/'bindings'
 subprocess.run(['gcc','-O2',str(p),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
frontend=(R/'platform/frontend.inc').read_text()
assert 'BTN_A' not in frontend and 'B/START SELECT  Y BACK' in frontend
assert 'BTN_SL' not in (R/'platform/main.c').read_text()
report=dict(passed=True,cases=65536,fire='B/Y',menu_confirm='B/Start',menu_back='Y',
 shortcut=None,both_buttons_attack=True,high_bits_ignored=True,
 rom_sha256=hashlib.sha256((R/'default/BARBARIN.UZE').read_bytes()).hexdigest())
(R/'build/pad8-bindings-check.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps(report,indent=2))
