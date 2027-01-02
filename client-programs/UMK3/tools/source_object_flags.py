"""Source evidence for object collision immunity across process takeovers."""
import hashlib,re,struct
from pathlib import Path
from source_combat import check_executable

SOURCE=Path(__file__).resolve().parents[1]/'build/reference/umk3/src'


def function(file,name):
    text=(SOURCE/file).read_text()
    # Some source documentation names a different function from the one
    # below it (notably generic_airborn_hit/r_airborn_duck_kick). Mask
    # comments and literals without changing offsets, then find a complete
    # declaration at the start of a code line. Keep the original body text
    # so existing provenance/call-order assertions still see its comments.
    tokens=r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|/\*[\s\S]*?\*/|//[^\n]*'
    code=re.sub(tokens,lambda m:re.sub(r'[^\n]',' ',m[0]),text)
    m=re.search(r'^\s*(?:(?:static|inline|extern)\s+)*(?:void|WORD|LONG)\s+'+re.escape(name)+r'\([^;{}]*?\)\s*\{',code,re.M)
    assert m,(file,name)
    depth=1;end=m.end()
    while depth:
        assert end<len(code),(file,name,'Unclosed function body')
        depth+=(code[end]=='{')-(code[end]=='}');end+=1
    return text[m.end():end-1]


def verify(exe):
    base=check_executable(exe)
    checks={0x80066578:0x8e020024,0x80066588:0x34420100,
        0x8006658c:0xae020024,0x80066648:0x8e020024,
        0x8006664c:0x2403feff,0x80066650:0x00431024,
        0x80066654:0xae020024,0x80073ff4:0x0c014ef3}
    for a,w in checks.items():
        got=struct.unpack_from('<I',exe,a-base+2048)[0];assert got==w,(hex(a),hex(got),hex(w))
    assert re.search(r'#define M_NOCOL\s+0x0100',(SOURCE/'MKOBJ.H').read_text())
    takeover=function('MKUTIL.C','takeover_him_routine')
    assert 'fastxfer(' in takeover and 'M_NOCOL' not in takeover and 'back_to_normal' not in takeover
    air=function('MKSLAM.C','air_slamed_by_kano')
    assert air.count('flight(')==2 and 'land_on_my_back();' in air
    assert 'reaction_start_chores' not in air and 'back_to_normal' not in air
    getup=function('MKREACT.C','gup2')
    assert getup.index('check_stay_down();')<getup.index('back_to_normal();')
    chores=function('MKREACT.C','reaction_start_chores')
    assert 'M_NOCOL' in chores and 'M_NOCOL' in function('MKUTIL.C','back_to_normal')
    assert 'back_to_normal();' in function('MKSLAM.C','body_slam_init')
    for name in ('init_special','air_init_special'):
        assert 'M_NOCOL' not in function('MOVES.C',name)
    return dict(source='MKOBJ M_NOCOL; MKPROP bicycle set/clear; MKUTIL takeover_him_routine/back_to_normal; MKSLAM air_slamed_by_kano; MKREACT reaction_start_chores/gup2',
        instructions={hex(a):hex(w) for a,w in checks.items()},object_mask=0x100,
        preserved_by=['TH_NORMAL','TH_SR','init_special','air_init_special','Kano air-slam first fall','Kano air-slam bounce'],
        cleared_by=['bicycle miss ascent exit','reaction_start_chores','back_to_normal','gup2 after check_stay_down'],
        collision_scope='Ordinary strike/projectile checks use M_NOCOL. The original Kano air-grab predicate and decoy_collision_check do not test this bit; those paths retain their separate source rules.',
        source_files={n:hashlib.sha256((SOURCE/n).read_bytes()).hexdigest() for n in ['MKOBJ.H','MKPROP.C','MKSLAM.C','MKUTIL.C','MKREACT.C','MOVES.C']})
