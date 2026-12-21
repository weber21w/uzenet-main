"""Share the existing game/pose code with the SFA2 platform, without translating rules."""
from pathlib import Path
import hashlib,json,sys,os
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'default/sfa';OUT.mkdir(exist_ok=True)
source=(ROOT/'Barbarian.c').read_text()
def function(name):
    import re
    match=re.search(r'(?m)^(?:static )?(?:BARB_NOINLINE )?[^\n;{}]*\b'+name+r'\([^;\n]*\)\{',source)
    assert match,name
    start=match.start();at=source.index('{',start);depth=1;end=at+1
    while depth:
        if source[end]=='{':depth+=1
        if source[end]=='}':depth-=1
        end+=1
    return source[start:end]+'\n'
def write(name,text):
    p=OUT/name
    if not p.exists() or p.read_text()!=text:p.write_text(text)
game=function('BarbarianRoundClockStep')+source[source.index('static void BarbarianSetOriginalDefaults'):source.index('static void BarbarianSdLoadSector')]

# Eight-bit physical controls: B and Y share the original fire action.
# Keep the canonical rules/reference source intact; change only the adapter.
old_fire='if(joy & (BTN_A | BTN_B | BTN_X | BTN_Y))'
assert game.count(old_fire)==1
game=game.replace(old_fire,'if(joy & (BTN_B | BTN_Y))')
# The local kernel supplies exactly eight physical bits. Canonical pad flags
# also fit in one byte; retain zero extension when stored in BarbarianInput.
assert 'static u16 BarbarianPadFromJoy(u16 joy)' in game
game=game.replace('static u16 BarbarianPadFromJoy(u16 joy)','static u8 BarbarianPadFromJoy(u8 joy)')
game=game.replace('u16 p = (joy >> 4) & 15;','u8 p = (joy >> 4) & 15;')

# Retain source-derived startup differences for auditing. The runtime loader
# uses the immutable SPI template packed from the same source assignments.
# Reject expressions outside the constant/field-add initializer grammar.
def assignments(text,values):
    import re
    text=re.sub(r'/\*.*?\*/','',text,flags=re.S)
    for field,expression in re.findall(r'g->(\w+)\s*=\s*([^;]+);',text):
        expression=re.sub(r'g->(\w+)',lambda m:str(values.get(m[1],0)),expression)
        expression=re.sub(r'(?<=\d)[uU]\b','',expression)
        assert re.fullmatch(r'[\d\s+]+',expression),expression
        values[field]=eval(expression,{'__builtins__':{}})
    return values
defaults=function('BarbarianSetOriginalDefaults')
expected=assignments(defaults,{})
startup_xb=expected['xB']
reset=(ROOT/'data/source-round-reset.inc').read_text()
base=assignments(reset,{'xB':startup_xb})
overrides={k:expected.get(k,0) for k in sorted(set(expected)|set(base))
           if expected.get(k,0)!=base.get(k,0)}
compact='static void BarbarianSetOriginalDefaults(BarbarianState *g){\n'
compact+='    BarbarianLoadDefaults(g);\n}\n'
game=game.replace(defaults.rstrip(),compact.rstrip(),1)
write('startup-defaults.json',json.dumps(dict(expected=expected,overrides=overrides),indent=2)+'\n')
game+=function('BarbarianTick')+function('BarbarianInit')+function('BarbarianReadInput')
write('game.inc',game)
import re
write('sfx_ids.h','\n'.join(re.findall(r'^#define BARB_SFX_.*$',(ROOT/'Barbarian.h').read_text(),re.M))+'\n')
render=function('BarbarianMapOriginalSprite')+(ROOT/'platform/fighters.inc').read_text()
write('render.inc',render)
sys.path.insert(0,str(ROOT/'platform/sfa2'))
from scanout_kernel import generate
generate(OUT)
digest=hashlib.sha256(b'Barbarian SFA2 video/audio v1\0')
# Fatal-state rules differ: reject cross-edition online play.
digest.update(b'public-display=' + os.environ.get('BARB_PUBLIC','0').encode() + b'\0')
for folder in (ROOT,ROOT/'network',ROOT/'data',ROOT/'platform',ROOT/'platform/sfa2',ROOT/'platform/kernel'):
    for path in sorted(folder.rglob('*') if folder in (ROOT/'platform/sfa2',ROOT/'platform/kernel') else folder.iterdir()):
        if path.is_file() and path.suffix.lower() in ('.c','.h','.inc','.s','.dat'):
            digest.update(path.relative_to(ROOT).as_posix().encode()+b'\0'+path.read_bytes())
write('network_compat.h','#define BARB_NET_COMPAT_BYTES '+','.join(map(str,digest.digest()[:4]))+'\n')
write('game-source.json',json.dumps({'source':'Barbarian.c','game_sha256':hashlib.sha256(game.encode()).hexdigest(),
    'display':'SFA2 fifo_display scanout, cropped 160x128 view, SPI front/back buffers',
    'audio':'SFA2 mixer timing, streamed PCM4 SID music + two ADPCM2 effects' if os.environ.get('BARB_SID','1')=='1' else 'SFA2 ADPCM4 music lane muted + two ADPCM2 effects'},indent=2)+'\n')
