#!/usr/bin/env python3
"""Capture original/AVR menu sections and colors, excluding artifact fringes."""
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import zipfile
import tempfile

from PIL import Image, ImageDraw
from emulator_session import Emulator, ReleasePrograms, symbol
from compare_tas_gameplay import party_from_original, seed
from analyze_reference_tas import variables, state
from compare_emulator_visuals import native_view

ROOT=Path(__file__).resolve().parents[1]
BUILD=ROOT/'tests/build/tas-replay'
OUT=ROOT/'tests/results/ui_style_audit'
STARTUP=[('title',600), *[(f'learn_{i}',1200+(i-1)*600)for i in range(1,8)],
         ('top_ten',6000),('points_health',6600),('points_resources',7200),
         ('points_occupation',7800),('occupation',8700),('occupation_info',9300),('naming',10200)]
JOURNEY=[('commands',9240),('supplies',9600),('map',10800),('pace',12000),
         ('pace_info',12600),('rations',14400),('rest',15600),('hunt_instructions',16800)]

def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()

def prepare():
    src=ROOT/'reference/adelikat-oregontrail.bk2'
    with zipfile.ZipFile(src)as z:
        lines=z.read('Input Log.txt').decode().splitlines()
        keys=lines[0].split('#')[1].strip('|').split('|')
        original=[l for l in lines if l.startswith('|')]
        for name,prefix,finish,events in [
            ('startup',825,10500,[(825,'2\r'),*[(1500+i*600,' ')for i in range(7)],
                (5300,'3\r'),(6300,'Y\r'),(6900,' '),(7500,' '),(8100,' '),
                (8300,'1\r'),(8900,'4\r'),(9500,' '),(9800,'1\r')]),
            ('journey',9275,17100,[(9275,'2\r'),(9900,' '),(10500,'3\r'),(11100,' '),
                (11700,'4\r'),(12300,'4\r'),(12900,' '),(13500,'1\r'),
                (14100,'5\r'),(14700,'1\r'),(15300,'6\r'),(15900,'0\r'),(16500,'8\r')]),
            ('store',1837,6900,[(2700,'1\r'),(3300,'3\r'),(3900,'2\r'),(4500,'0\r'),
                (5100,'3\r'),(5700,'0\r'),(6300,'4\r')]),
            ('matt',1656,2100,[]),('arrival',29880,30600,[])]:
            frames=original[:prefix]+['|'+'.'*len(keys)+'|']*(finish-prefix)
            for frame,text in events:
                for i,ch in enumerate(text):
                    k='Return'if ch=='\r'else'Space'if ch==' 'else ch
                    for f in range(frame+i*2,frame+i*2+(6 if ch=='\r'else 1)):
                        a=list(frames[f]);a[1+keys.index(k)]=k[0];frames[f]=''.join(a)
            out=BUILD/f'ui-style-{name}.bk2'
            with zipfile.ZipFile(out,'w',compression=zipfile.ZIP_DEFLATED)as target:
                for e in z.infolist():target.writestr(e.filename,
                    '\n'.join([lines[0],'[Input]']+frames+['[/Input]'])+'\n'
                    if e.filename=='Input Log.txt'else z.read(e.filename))
            out.with_suffix('.json').write_text(json.dumps(dict(original_movie_sha256=digest(src),
                movie_sha256=digest(out),unchanged_prefix_frames=prefix,events=events,
                guest_ram_rng_code_core_patches=False),indent=2)+'\n')

def capture(executable,label,travel_only=False):
    dest=OUT/label;dest.mkdir(parents=True,exist_ok=True)
    rom=ROOT/'default/OREGON85.UZE';programs=ReleasePrograms(ROOT)
    report=dict(rom_sha256=digest(rom),emulator=str(Path(executable).resolve()),
                emulator_sha256=digest(Path(executable)),sd_input_files=['OREGON85.UZE'],scenes={})
    if travel_only:
        report=json.loads((dest/'capture.json').read_text())
        assert report['rom_sha256']==digest(rom)
    config='ResidentBootloaderVersion=5\n'

    def session(emu,elf):
        key=symbol(elf,'bufferedKey');shift=symbol(elf,'bufferedKeyShifted')
        render=symbol(elf,'render_lines_count')
        def keys(text):
            for ch in text:
                emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300)
                emu.write('SRAM',shift,bytes((ord(ch),)));emu.write('SRAM',key,bytes((ord(ch),)))
                emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300);emu.run(8)
        def shot(name):
            emu.run(20);emu.wait(lambda:emu.read('SRAM',render,1)==b'\xc0',step=4,frames=500)
            path=dest/(name+'.png')
            for attempt in range(60):
                emu.screenshot(path)
                if Image.open(path).convert('RGB').getbbox():break
                emu.run(1+attempt%3)
                emu.wait(lambda:emu.read('SRAM',render,1)==b'\xc0',step=1,frames=500)
            else:raise AssertionError(('black',name))
            hgr=emu.read('SPIRAM',0,7680);(dest/(name+'.hgr')).write_bytes(hgr)
            report['scenes'][name]=dict(png_sha256=digest(path),hgr_sha256=hashlib.sha256(hgr).hexdigest())
            (dest/'capture.json').write_text(json.dumps(report,indent=2)+'\n')
            print(label,name,flush=True)
        return keys,shot

    def travel():
        baseline=json.loads((ROOT/'tests/results/tas_accuracy/original_tas_baseline.json').read_text())
        with Emulator(executable,rom,config)as emu:
            p=party_from_original(baseline['fixtures']['departure']['state']);p.route=0;p.leg_prompt=1
            seed(emu,p);emu.wait(lambda:programs.active(emu,'journey',consumed=True));emu.run(140)
            keys,shot=session(emu,programs.elf['journey']);emu.press(8);emu.run(8);shot('travel_status')
        (dest/'capture.json').write_text(json.dumps(report,indent=2)+'\n')
    if travel_only:travel();return

    with Emulator(executable,rom,config)as emu:
        emu.run(500);keys,shot=session(emu,programs.elf['menu']);shot('title')
        main_flash=emu.read('FLASH',0,65536);main_eeprom=emu.read('EEPROM',0,2048)
        main_guards={0xf030//2}|{i//2 for i in range(0xf000,0x10000,2)if main_flash[i:i+2]in(b'\xe8\x95',b'\xf8\x95')}
        for address in main_guards:emu.command(f'BREAK SET {address}')
        emu.flash_guard_addresses=main_guards
        keys('2\r')
        for i in range(1,8):shot(f'learn_{i}');emu.press(8)
        keys('3\r');emu.run(160);shot('top_ten');keys('Y')
        for name in ['points_health','points_resources','points_occupation']:shot(name);emu.press(8)
        keys('1\r');shot('occupation');keys('4\r');shot('occupation_info');emu.press(8)
        keys('1\r');shot('naming')
        keys('a\r\r\r\r\rY');emu.run(140);shot('month')
        keys('2\r');emu.run(36);keys('  ');shot('matt_intro')
        keys('  ');shot('general_store')
        for name,entry in [('buy_oxen','1'),('buy_food','2'),('buy_clothing','3'),('buy_ammo','4')]:
            keys(entry);shot(name);keys('\x1b')
        assert emu.read('FLASH',0,65536)==main_flash and emu.read('EEPROM',0,2048)==main_eeprom
        report['startup_menu_flash_eeprom_unchanged']=True
        report['startup_menu_programming_or_spm_hits']=0

    with zipfile.ZipFile(BUILD/'full/snapshots.zip')as z:original=state(variables(z.read('ram/09240.bin')))
    with Emulator(executable,rom,config)as emu:
        p=party_from_original(original);p.route=255;seed(emu,p)
        emu.wait(lambda:programs.active(emu,'journey',consumed=True));emu.run(140)
        keys,shot=session(emu,programs.elf['journey']);shot('commands')
        flash=emu.read('FLASH',0,65536);eeprom=emu.read('EEPROM',0,2048)
        guards={0xf030//2}|{i//2 for i in range(0xf000,0x10000,2)if flash[i:i+2]in(b'\xe8\x95',b'\xf8\x95')}
        for address in guards:emu.command(f'BREAK SET {address}')
        emu.flash_guard_addresses=guards
        for name,entry,leave in [('supplies','2\r',' '),('map','3\r',' '),
                ('pace','4\r',None),('pace_info','4\r',' '),
                ('rations','\x1b5\r','\x1b'),('rest','6\r','0\r'),
                ('hunt_instructions','8\r',None)]:
            keys(entry);shot(name)
            if leave:keys(leave)
        assert emu.read('FLASH',0,65536)==flash and emu.read('EEPROM',0,2048)==eeprom
        report['resident_menu_flash_eeprom_unchanged']=True
        report['resident_menu_programming_or_spm_hits']=0
        report['journey_setup']='One original frame9240 party checkpoint; route sentinel for command menu, then keyboard input only'
    (dest/'capture.json').write_text(json.dumps(report,indent=2)+'\n')

    travel()

def gallery(label):
    dest=OUT/label;report=json.loads((dest/'capture.json').read_text());rows=[]
    groups=[('startup',STARTUP),('journey',JOURNEY)]
    if label!='before':groups += [('store',[('general_store',2400),('buy_oxen',3000),('buy_food',4200),('buy_clothing',5400),('buy_ammo',6600)]),('matt',[('matt_intro',2100)]),('arrival',[('arrival',30600)]),('full',[('congratulations',30278),('score',30458),('travel_status',4200),('month',1500)])]
    for folder,scenes in groups:
        capture=BUILD/('ui-style-'+folder if folder!='full' else 'full')
        manifest=json.loads((capture/'replay_manifest.json').read_text())
        assert not manifest['core_modified'] and manifest['game_hash_verified']
        assert digest(capture/'snapshots.zip')==manifest['capture_files']['snapshots.zip']
        with zipfile.ZipFile(capture/'snapshots.zip')as z:
            for name,frame in scenes:
                # The original title snapshot600 is its boot splash; use the
                # separately held title-menu capture for the menu audit.
                if name=='title':
                    with zipfile.ZipFile(BUILD/'visual-title/snapshots.zip')as t:raw=t.read('video/01500.bgra')
                elif name=='commands':
                    with zipfile.ZipFile(BUILD/'full/snapshots.zip')as t:raw=t.read('video/09300.bgra')
                else:raw=z.read(f'video/{frame:05d}.bgra')
                apple=Image.frombytes('RGBA',(560,384),raw,'raw','BGRA').convert('RGB')
                port,bounds=native_view(dest/(name+'.png'))
                assert port.getbbox(),('blank normalized native capture',name)
                apple.save(dest/(name+'_apple.png'));port.save(dest/(name+'_uzebox.png'))
                pair=Image.new('RGB',(1144,432),'#171d25');d=ImageDraw.Draw(pair)
                d.text((12,8),name+' | sections/colors only',fill='white')
                d.text((12,28),'Apple II / Virtu',fill='white');d.text((580,28),'Uzebox / CUzeBox',fill='white')
                pair.paste(apple,(12,48));pair.paste(port,(580,48));pair.save(dest/(name+'_pair.png'))
                rows.append(f'<h2>{name}</h2><img src="{name}_pair.png" alt="{name}: Apple II left, Uzebox right">')
    for name in ('win_top_ten','main_top_ten_after_win'):
        path=dest/(name+'.png')
        if path.exists():
            im,_=native_view(path);assert im.getbbox(),('blank supplemental capture',name)
            im.save(dest/(name+'_uzebox.png'))
            rows.append(f'<h2>{name}</h2><p>Native confirmation of WIN2000 normal headings / MENU2005 inverse headings. The source BASIC is checked directly; this supplemental image is not an Apple II image pair.</p><img style="max-width:560px" src="{name}_uzebox.png" alt="{name}">')
    (dest/'index.html').write_text('<!doctype html><meta charset="utf-8"><title>Menu sections and colors</title><style>body{background:#171d25;color:white;font:16px system-ui;margin:24px}img{max-width:100%;image-rendering:pixelated}h2{margin-top:30px}</style><h1>Menu sections and colors</h1><p>Actual emulator output. Ignore fringes; compare normal/inverse panels and intended colors. Geometry is not asserted identical. Some captures use different seeded dates, quantities and names; game-state values are not compared here.</p>'+''.join(rows))
    print(dest/'index.html')


def fallback_capture(executable):
    """Labeled cold-data corruption: partial decode must clear before fallback."""
    rom=ROOT/'default/OREGON85.UZE';raw=bytearray(rom.read_bytes())
    cache=json.loads((ROOT/'data/generated/sd/manifest.json').read_text())
    page=next(e for e in cache['cold_entries']if e['name']=='UI_OCCUPATION_INFO_PCK')
    offset=61952+page['offset'];raw[offset:offset+page['length']]=bytes(page['length'])
    with tempfile.TemporaryDirectory(prefix='oregon-menu-fallback-')as tmp:
        fault=Path(tmp)/'OREGON85.UZE';fault.write_bytes(raw)
        with Emulator(executable,fault)as emu:
            elf=ReleasePrograms(ROOT).elf['menu'];key=symbol(elf,'bufferedKey');shift=symbol(elf,'bufferedKeyShifted')
            def keys(text):
                for ch in text:
                    emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300)
                    emu.write('SRAM',shift,bytes((ord(ch),)));emu.write('SRAM',key,bytes((ord(ch),)))
                    emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300);emu.run(8)
            emu.run(500);flash=emu.read('FLASH',0,65536);eeprom=emu.read('EEPROM',0,2048)
            guards={0xf030//2}|{i//2 for i in range(0xf000,0x10000,2)if flash[i:i+2]in(b'\xe8\x95',b'\xf8\x95')}
            for address in guards:emu.command(f'BREAK SET {address}')
            emu.flash_guard_addresses=guards
            # Both ordinary Back paths return to a menu that can reopen Learn.
            source=ROOT/'data/runtime/menu_pages'
            for back in ('keyboard_escape','joypad_b'):
                keys('2\r');emu.run(60)
                assert emu.read('SPIRAM',0,7680)==(source/'learn_1.hgr').read_bytes()
                if back=='keyboard_escape':keys('\x1b')
                else:emu.press(1)
                emu.run(12)
            keys('2\r');emu.run(60);keys(' ');emu.run(60)
            assert emu.read('SPIRAM',0,7680)==(source/'learn_2.hgr').read_bytes()
            emu.press(1);keys('1\r');keys('4')
            # This bottom row is untouched by fallback text. The corrupt stream
            # emits only a partial image, leaving its right side dirty unless
            # the failure path explicitly clears the framebuffer.
            emu.write('SPIRAM',191*40,bytes((0x55,))*40);keys('\r');emu.run(80)
            hgr=emu.read('SPIRAM',0,7680);assert hgr[191*40:]==bytes(40)
            assert hgr[18*40:36*40]!=bytes(18*40),'fallback text is missing'
            emu.press(1);emu.run(20);keys('4\r');emu.run(80)
            assert emu.read('SPIRAM',0,7680)==hgr,'fallback depends on previous page pixels'
            keys('\x1b');emu.run(12)
            assert emu.read('FLASH',0,65536)==flash and emu.read('EEPROM',0,2048)==eeprom
    report=dict(status='PASS',rom_sha256=digest(rom),fault_rom_sha256=hashlib.sha256(raw).hexdigest(),
        injected_fault=dict(asset=page['name'],offset=offset,length=page['length'],replacement='zero bytes, deliberately incomplete PCK'),
        planted_stale_row=191,fallback_erases_stale_pixels=True,fallback_repeatable_identical=True,
        keyboard_escape_joypad_b_and_keyboard_space_verified=True,programming_or_spm_hits=0,flash_eeprom_unchanged=True,
        scope='Labeled cold asset corruption and one planted framebuffer row; no game/RNG/code patches. Valid information-page bytes and both Back paths are verified in the same resident session.')
    (OUT/'fallback-verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--prepare',action='store_true')
    p.add_argument('--fallback',metavar='EMULATOR');p.add_argument('--capture',metavar='EMULATOR');p.add_argument('--travel-only',action='store_true');p.add_argument('--label',default='after');args=p.parse_args()
    if args.fallback:fallback_capture(args.fallback)
    elif args.prepare:prepare()
    elif args.capture:capture(args.capture,args.label,args.travel_only)
    else:gallery(args.label)

if __name__=='__main__':main()
