#!/usr/bin/env python3
"""Check intended normal/inverse regions and HGR color classes on actual AVR captures.

This deliberately does not measure RGB fringe, display phase or geometric parity.
Expected styles come from MENU2005/2207/2222/7410, PACE50100,
BUY SUPPLIES3000, OREGON TRAIL315/320, HUNT50010 and WIN601/606.
"""
import hashlib
import json
from pathlib import Path
import re
import zipfile
from PIL import Image
from build_runtime_blob import extract_array
from mecc_ima_preview import parse_ima,unpack_bitmap
from apple2_dos33_extract import catalog,extract_one
from build_raft_assets import basic_listing

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'tests/results/ui_style_audit'

def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    directory=OUT/'after';capture=json.loads((directory/'capture.json').read_text())
    score_capture=json.loads((ROOT/'tests/results/score_rules_emulator.json').read_text())
    assert capture['rom_sha256']==score_capture['rom_sha256']==digest(ROOT/'default/OREGON85.UZE')
    checks=[]
    font=extract_array(ROOT/'data/generated/font/mecc_font.inc','mecc_font_rows')
    def hgr(name):
        path=directory/(name+'.hgr');raw=path.read_bytes();assert len(raw)==7680
        if name in capture['scenes']:assert digest(path)==capture['scenes'][name]['hgr_sha256']
        else:assert digest(path)==score_capture['style_capture_files'][name]['hgr']
        return raw
    def inverse_text(name,x,y,text):
        raw=hgr(name)
        for i,ch in enumerate(text):
            glyph=font[(ord(ch)-32)*8:(ord(ch)-31)*8]
            assert all(raw[(y+j)*40+x+i]==(~v&127)for j,v in enumerate(glyph)),(name,x+i,y,ch)
        checks.append(name+': inverse '+text)
    for name,x,y in [('top_ten',6,21),('top_ten',19,21),('top_ten',32,21),
                     ('points_health',2,82),('points_health',22,82),
                     ('points_resources',2,66),('points_resources',24,66)]:
        assert hgr(name)[y*40+x]==127,(name,x,y,'white heading fill')
        checks.append(f'{name}: solid white heading at{x},{y}')
    for x,y,text in [(6,23,'Name'),(19,23,'Points'),(32,23,'Rating')]:inverse_text('top_ten',x,y,text)
    for name,x,y,text in [('points_health',2,84,'Health of'),('points_health',23,84,'Points per'),
                          ('points_resources',2,68,'Resources of'),('points_resources',24,68,'Points per')]:inverse_text(name,x,y,text)
    raw=hgr('learn_6')
    for bx,phase,odd,color in [(4,1,1,'orange'),(13,0,1,'green'),(22,1,0,'blue'),(31,0,0,'violet')]:
        for y in range(114,144):
            for x in range(bx,bx+7):
                expected=(42 if (x&1)^odd else 85)|(128 if phase else 0)
                assert raw[y*40+x]==expected,(color,x,y,raw[y*40+x],expected)
        checks.append('monitor swatch: '+color)
    raw=hgr('pace_info')
    for x,y,w in [(1,20,6),(1,60,9),(1,120,8)]:
        assert all(raw[y*40+b]==(0xaa if b&1 else 0xd5)for b in range(x,x+w)),('blue underline',y)
        checks.append(f'pace info: blue underline at{y}')
    raw=hgr('general_store')
    for y in (5,47,100):
        # Item rows use nine-line spacing and no longer overwrite the rule.
        columns=range(7,39)
        assert all(raw[yy*40+x]==(85 if x&1 else 42)for yy in range(y,y+2)for x in columns),('green store rule',y)
        checks.append(f'store rule: green at{y}')
    raw=hgr('hunt_instructions');original=(ROOT/'data/runtime/hunting_instructions.hgr').read_bytes()
    text_catalog={e['id']:e['text']for e in json.loads((ROOT/'data/runtime/ui_strings.json').read_text())}
    hint_records=json.loads((ROOT/'data/runtime/ui_line_sets.json').read_text())['HUNT_INSTR']
    hints={yy*40+x for _,col,y,ident,_ in hint_records for yy in range(y,y+8)for x in range(col,col+len(text_catalog[ident]))}
    assert all(original[i]==0 for i in hints),'extra controls must not cover source artwork'
    assert all(raw[i]==original[i]for i in range(7680)if i not in hints)
    checks.append('hunting instructions: original complete page; extra pad hints use blank space')
    raw=hgr('travel_status')
    for x,y in [(18,156),(20,166),(20,176)]:
        actual=bytes(raw[(y+j)*40+x]for j in range(8))
        matches=[str(n)for n in range(10)if actual==bytes(~v&127 for v in font[(48+n-32)*8:(49+n-32)*8])]
        assert matches,('status number must be an inverse digit',x,y,actual.hex())
        checks.append(f'travel numeric field: black on white at{x},{y}')
    inverse_text('arrival',5,162,'The Willamette Valley, Oregon')
    inverse_text('score',5,2,'Points for arriving in Oregon')
    assert all(hgr('arrival')[161*40+x]==127 for x in range(40))
    assert all(hgr('score')[1*40+x]==127 for x in range(2,38))
    raw=hgr('score');glyph=font[(ord('5')-32)*8:(ord('5')-31)*8]
    assert all(raw[(30+j)*40+3]==v&127 for j,v in enumerate(glyph)),'normal score quantity must remain white on black'
    checks.append('score rows: normal white on black; inverse mode restored')
    for x,text in [(6,'Name'),(19,'Points'),(32,'Rating')]:
        inverse_text('main_top_ten_after_win',x,23,text)
        assert hgr('main_top_ten_after_win')[21*40+x]==127
        raw=hgr('win_top_ten')
        assert raw[21*40+x]==0
        for i,ch in enumerate(text):
            glyph=font[(ord(ch)-32)*8:(ord(ch)-31)*8]
            assert all(raw[(23+j)*40+x+i]==v&127 for j,v in enumerate(glyph)),('normal WIN heading',ch)
        checks.append('post-game Top Ten: normal '+text)
    source_rules=[]
    for diskno,name,number,token in [(1,'MENU',2005,'INVERSE'),(1,'MENU',2207,'INVERSE'),
        (1,'MENU',2222,'INVERSE'),(1,'MENU',7410,'5 * (L = 0)'),
        (1,'PACE.LIB',50100,'HCOLOR= 6'),(1,'BUY SUPPLIES',3000,',270,7,1'),
        (1,'OREGON TRAIL',315,'INVERSE'),(1,'HUNT.LIB',50010,'IMAGE,1,30,78'),
        (2,'WIN',601,'INVERSE'),(2,'WIN',606,'INVERSE'),(2,'WIN',2000,'"Name"')]:
        disk=(ROOT/f'reference/disks/Oregon_Trail_Disk_{diskno}_of_2.dsk').read_bytes()
        entry=next(e for e in catalog(disk)if e['name']==name);program,_=extract_one(disk,entry)
        line=next(s for s in basic_listing(program).splitlines()if s.startswith(str(number)+' '))
        assert token in line,(name,number,token)
        if name=='WIN'and number==2000:assert 'INVERSE'not in line
        source_rules.append(dict(disk=diskno,program=name,line=number,raw_program_sha256=hashlib.sha256(program).hexdigest()))
    source=[]
    for folder,frame,points in [('startup',6000,[(32,19),(128,19),(206,19)]),
        ('startup',6600,[(8,82),(148,82)]),('startup',7200,[(8,64),(168,64)]),
        ('arrival',30600,[(10,161)])]:
        base=ROOT/'tests/build/tas-replay'/('ui-style-'+folder)
        manifest=json.loads((base/'replay_manifest.json').read_text())
        assert not manifest['core_modified'] and manifest['game_hash_verified']
        assert digest(base/'snapshots.zip')==manifest['capture_files']['snapshots.zip']
        assert digest(ROOT/'tests/build/tas-replay'/('ui-style-'+folder+'.bk2'))==manifest['movie_sha256']
        with zipfile.ZipFile(base/'snapshots.zip')as z:im=Image.frombytes('RGBA',(560,384),z.read(f'video/{frame:05d}.bgra'),'raw','BGRA')
        for x,y in points:assert im.getpixel((2*x,2*y))[:3]==(255,255,255),(folder,frame,x,y)
        source.append(dict(capture=folder,frame=frame,verified_white_region_points=points,manifest_sha256=digest(base/'replay_manifest.json')))
    report=dict(status='PASS',audited_rom_sha256=capture['rom_sha256'],
        intended_color_and_inverse_checks=len(checks),checks=checks,original_core_white_panel_checks=source,
        source_style_rules=source_rules,captured_menu_screens=len(capture['scenes']),terminal_style_screens=len(score_capture['style_capture_files']),
        resident_menu_programming_or_spm_hits=capture['resident_menu_programming_or_spm_hits'],
        resident_menu_flash_eeprom_unchanged=capture['resident_menu_flash_eeprom_unchanged'],
        scope='Actual AVR HGR bytes and original emulator normal/inverse panels; intended color classes and restored source keyboard bitmap. Excludes RGB fringes, timing, exact geometry and all-game branch coverage.')
    (OUT/'verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
