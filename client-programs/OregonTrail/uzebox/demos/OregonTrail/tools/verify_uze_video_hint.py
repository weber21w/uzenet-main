#!/usr/bin/env python3
"""Check ROM-selected hi-res sampling on a current CUzeBox build.

Keep raw cycle captures for pixel diagnostics, and capture the real display
separately so video sampling/filter policy is not bypassed in visual reviews.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
from PIL import Image
from emulator_session import Emulator,ReleasePrograms,symbol
from compare_tas_gameplay import seed
from party_wire import sample_party
from stage_container import verify_release

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'tests/results/hires_hint'
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()

def stage_entries(image):
    footer=image[-512:]
    return [struct.unpack_from('<B3xIII',footer,16+i*16)for i in range(footer[6])]

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',type=Path,default=ROOT/'tests/build/cuzebox-latest/cuzebox')
    p.add_argument('--baseline',type=Path,help='Optional historical ROM for a metadata-only/identity-only comparison')
    p.add_argument('--allow-build-update',action='store_true',help='Allow only UZROMID1 build bytes and their CRCs to differ in AVR programs')
    args=p.parse_args();OUT.mkdir(parents=True,exist_ok=True)
    rom=ROOT/'default/OREGON85.UZE';new=rom.read_bytes();assert verify_release(new)==2
    assert new[0x19c]&4
    for _,off,_,_ in stage_entries(new):assert new[off+0x19c]&4
    changed=None
    if args.allow_build_update and not args.baseline:p.error('--allow-build-update requires --baseline')
    if args.baseline:
        old=args.baseline.read_bytes()
        assert len(new)==len(old)and new[0x19c]==(old[0x19c]|4)
        allowed={0x19c}
        def program_equal(start,end):
            if not args.allow_build_update:
                assert new[start:end]==old[start:end]
                return
            marker=old.find(b'UZROMID1OREGON85',start,end)
            if marker<0:
                assert new[start:end]==old[start:end]
                return
            assert new[marker:marker+16]==old[marker:marker+16]
            build=range(marker+16,marker+20)
            assert all(a==b or start+i in build for i,(a,b)in enumerate(zip(old[start:end],new[start:end])))
            allowed.update(build)
            allowed.update(range(start-512+0x14e,start-512+0x152))
        program_equal(512,61952)
        for (ident,off,length,_),(old_id,old_off,old_length,_)in zip(stage_entries(new),stage_entries(old)):
            assert(ident,off,length)==(old_id,old_off,old_length)
            assert new[off+0x19c]==(old[off+0x19c]|4)
            program_equal(off+512,off+length)
            allowed.add(off+0x19c)
        footer=len(new)-512
        allowed.update(range(footer+12,footer+16))
        for i in range(2):allowed.update(range(footer+28+i*16,footer+32+i*16))
        changed={i for i,(a,b)in enumerate(zip(old,new))if a!=b}
        assert changed<=allowed,sorted(changed-allowed)
    programs=ReleasePrograms(ROOT)
    report=dict(status='PASS',rom_sha256=sha(rom),emulator=str(args.emulator.resolve()),
        emulator_sha256=sha(args.emulator),release_bytes=len(new),video_hint=4,
        all_avr_program_bytes_unchanged=(not args.allow_build_update)if args.baseline else None,
        program_change_scope=('UZROMID1 build only'if args.allow_build_update else'none')if args.baseline else'not compared',asset_data_unchanged=True if args.baseline else None,
        changed_container_bytes=len(changed)if changed is not None else None,sd_input_files=['OREGON85.UZE'],scenes={})
    build=args.emulator.parent/'build.json'
    if build.exists():
        report['emulator_build']=json.loads(build.read_text())
        assert report['emulator_build']['executable_sha256']==report['emulator_sha256']

    def status(emu):
        v=emu.command('EMU_STATUS')
        assert v['area_weighted_mode']==0 and v['area_weighted']==1 and v['render_path']==3,v
        assert v['spiram_pages']==0 and v['resident_bootloader_version']==5
        return {k:v[k]for k in ('area_weighted_mode','area_weighted','render_path','spiram_pages','resident_bootloader_version')}
    def capture(emu,name):
        state=status(emu)
        emu.screenshot(OUT/(name+'_cycle.png'))
        emu.screenshot(OUT/(name+'_display.png'),display=True)
        for suffix in ('cycle','display'):
            image=Image.open(OUT/(name+'_'+suffix+'.png'))
            assert image.convert('RGB').getbbox(),('blank',name,suffix)
            metadata=json.loads(image.info['CUEX.Capture'])
            assert metadata['path']==suffix
        report['scenes'][name]=dict(settings=state,
            cycle_png_sha256=sha(OUT/(name+'_cycle.png')),
            display_png_sha256=sha(OUT/(name+'_display.png')))

    with Emulator(args.emulator,rom)as emu:
        emu.run(500);capture(emu,'title')
        hgr=emu.read('SPIRAM',0,7680)
        assert hgr==(ROOT/'tests/results/title_indent/title.hgr').read_bytes()
        emu.command('EMU_SET area_weighted_mode 1')
        v=emu.command('EMU_STATUS');assert v['area_weighted_mode']==1 and v['area_weighted']==0
        emu.screenshot(OUT/'title_nearest_display.png',display=True)
        emu.command('EMU_SET area_weighted_mode 0');status(emu)
        assert emu.read('SPIRAM',0,7680)==hgr
        report['title_hgr_identical_to_previous_emulator']=True
        report['saved_override_and_hint_restore_verified']=True

    with Emulator(args.emulator,rom)as emu:
        party=sample_party();party.sound=0;seed(emu,party)
        emu.wait(lambda:programs.active(emu,'journey',consumed=True));emu.run(140)
        capture(emu,'journey')
        emu.press(8)
        view_addr=symbol(programs.elf['raft'],'oregon_raft_view')
        view=lambda:emu.read('SRAM',view_addr,1)[0]if programs.active(emu,'raft')else 0
        emu.wait(lambda:view()==1);emu.run(8);capture(emu,'end_choice')
        emu.press(8);emu.wait(lambda:view()==3);emu.run(8);capture(emu,'raft_instructions')
    report['scope']='Latest-build ROM-hint resolution, title framebuffer identity, actual display versus raw-cycle exports and chapter handoffs. No claim of full gameplay revalidation, analog video matching or changed raster timing.'
    (OUT/'verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
