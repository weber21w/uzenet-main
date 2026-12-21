"""Drive the linked AVR Draw routine; compare original pixels and RAM cells."""
import json,os,re,shutil,subprocess,time,sys
from emulator_test import Api,ROOT
from paths import emulator_command
from test_scanout import symbols
from check_link import free_port
from pack_sprites import partition,pack,unpack,cells,BASE

def main():
    annex_only='--annex-only' in sys.argv
    src=ROOT/'default/combat';out=ROOT/'default/parts-test';out.mkdir(exist_ok=True)
    for p in [*src.glob('*.DAT'),*src.glob('*.GBR')]:
        if not re.fullmatch(r'R[0-9A-F]{2}\.DAT',p.name) and p.name!='sfx-source.gbr':shutil.copy2(p,out/p.name)
    shutil.copy2(ROOT/'default/LINKAWAK.UZE',out/'LINKAWAK.UZE');(out/'eeprom.bin').write_bytes(bytes([255])*2048)
    s=symbols('combat');port=free_port();api=proc=None;report=dict(passed=False)
    atlas=(out/'SPRITES.DAT').read_bytes();bg=(out/'BEDROOM.DAT').read_bytes()
    frame_count=json.loads((src/'parts.json').read_text())['frames']
    (out/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=3\n')
    startup=None
    if os.name=='nt':startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    try:
        proc=subprocess.Popen(emulator_command(out/'LINKAWAK.UZE'),cwd=out,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        for _ in range(200):
            try:api=Api(port,pad8='ReadButtons8' in s);break
            except OSError:assert proc.poll() is None;time.sleep(.1)
        api.command('LOAD_ROM WAIT '+(out/'LINKAWAK.UZE').as_posix())
        def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
        def write(n,v):api.command(f'WRITE_MEM SRAM {s[n]} '+' '.join(map(str,v)))
        def run_to(n):
            api.command(f'RUN_TO {s[n]//2}')
            for _ in range(300):
                state=api.command('RUN_STATUS')
                if state['paused'] and not state['run_target_active']:return
                time.sleep(.002)
            raise TimeoutError(n)
        api.frames(300);write('created',[1]);write('opening_done',[1]);write('shields',[1])
        api.command('SET_INPUT 0 8 2');api.frames(120);api.command('SET_INPUT 0 256 2');api.frames(120)
        assert read('screen')==4 and read('opening_phase')==3
        write('actors',[48,64,0,6,0,0]);write('entity_count',[0]);api.frames(3)
        start=s['__bss_end'];end=min(4096,api.command('READ_REGS')['sp']-48)
        for at in range(start,end,64):api.command(f'WRITE_MEM SRAM {at} '+' '.join(['165']*min(64,end-at)))
        checked=saved=0
        def verify(graphic,original,x,y,remote=False,forced=False):
            nonlocal checked,saved
            run_to('Draw')
            encoded=(graphic+32 if graphic>=128 else graphic)|(128 if remote else 0)
            for r,v in [(24,48+x),(22,64+y),(20,encoded)]:api.command(f'WRITE_REG R{r} {v}')
            run_to('opening_prepare_end')
            v=unpack(original);pal=api.memory('SRAM',s['live_palette'],128)
            # Includes the preceding sprite footprint to check restoration.
            for yy in range(64,88):
                row=api.memory('SPIRAM',0x12000+yy*80+24,12)
                for xx in range(48,72):
                    cell=yy//8*20+xx//8
                    expected=(bg[cell*32+yy%8*4+xx%8//2]>>(0 if xx&1 else 4))&15
                    if 48+x<=xx<64+x and 64+y<=yy<80+y:
                        c=v[(yy-64-y)*16+xx-48-x]
                        if c:expected=c|8 if remote else c
                    actual=(row[(xx-48)//2]>>(0 if xx&1 else 4))&15
                    assert pal[bg[11520+cell]*16+actual]==pal[bg[11520+cell]*16+expected],('Pixels',graphic,x,y,remote,xx,yy,actual,expected)
            active=read('previous_count');expected_cells=cells(original,48+x,64+y,True)
            assert active==len(expected_cells),('RAM cells',graphic,x,y,active,len(expected_cells))
            saved+=len(cells(original,48+x,64+y))-active;checked+=1
            assert not read('live_error') and not read('live_missed') and not read('music_underruns',2)
        for i in range(0 if annex_only else frame_count):
            r=atlas[i*150:(i+1)*150];at=int.from_bytes(r[148:150],'little')-BASE;original=atlas[at:at+128]
            offsets=[(i&7,(i>>3)&7)]
            useful=[(x,y) for y in range(8) for x in range(8) if r[4+y]&(1<<x)]
            if useful:offsets.append(max(useful,key=lambda q:len(cells(original,*q))-len(cells(original,*q,True))))
            for x,y in set(offsets):verify(i,original,x,y)
            if i<29:verify(i,original,3,5,True)
        report.update(original_frames=0 if annex_only else frame_count,original_and_remote_pixels=not annex_only)
        powder=(out/'POWDER.DAT').read_bytes();powder_count=json.loads((src/'parts.json').read_text())['powder_frames']
        for i in range(0 if annex_only else powder_count):
            r=powder[i*150:(i+1)*150];at=int.from_bytes(r[148:150],'little')-0x1900
            for y in range(8):
                for x in range(8):verify(frame_count+i,powder[at:at+128],x,y)
        report['powder_annex_all_64_offsets_and_spi_bank_selection']=0 if annex_only else powder_count
        cukeman=(out/'CUKEMAN.DAT').read_bytes();cukeman_first=frame_count+powder_count
        for i in range(4):
            r=cukeman[i*150:(i+1)*150];at=int.from_bytes(r[148:150],'little')-0
            for y in range(8):
                for x in range(8):verify(cukeman_first+i,cukeman[at:at+128],x,y)
        report['cukeman_and_rock_source_poses_all_64_offsets_and_spi_annex']=4
        fairy_base=json.loads((src/'cukeman.json').read_text())['fairy_base']
        for i in range(2):
            r=cukeman[fairy_base+i*150:fairy_base+(i+1)*150];at=int.from_bytes(r[148:150],'little')
            for y in range(8):
                for x in range(8):verify(cukeman_first+4+i,cukeman[at:at+128],x,y)
        report['fairy_source_poses_all_64_offsets_and_spi_annex']=2

        for i,remote in (() if annex_only else ((128,False),(0,True),(129,False),(127,False),(128,False),(1,True),(132,False))):
            if i>=frame_count:continue
            r=atlas[i*150:(i+1)*150];at=int.from_bytes(r[148:150],'little')-BASE
            verify(i,atlas[at:at+128],0,0,remote)
        report['extended_native_ids_do_not_alias_remote_link_or_cache_mode']=not annex_only
        # Exercise the user's 14x14 example at every X/Y grid alignment. Force
        # pieces here even when their cell footprint equals the global crop.
        ball=pack([5 if 1<=x<=14 and 1<=y<=14 else 0 for y in range(16) for x in range(16)])
        sparse=pack([5 if (x<4 and y<4) or (x>=12 and y>=12) else 0 for y in range(16) for x in range(16)])
        for label,original in ([] if annex_only else [('ball',ball),('sparse',sparse)]):
            part=partition(original);record_at=json.loads((src/'cukeman.json').read_text())['fairy_base'];pointer=record_at+150
            record=bytes((0,0,16,16))+bytes([255]*8)+part[:8]+part[8:]+pointer.to_bytes(2,'little')
            for at,data in [(record_at,record),(pointer,original)]:
                for j in range(0,len(data),64):api.command(f'WRITE_MEM SPIRAM {0x10000+at+j} '+' '.join(map(str,data[j:j+64])))
            write('cached_graphic',[255,0])
            for y in range(8):
                for x in range(8):verify(cukeman_first+4,original,x,y,forced=True)
            report[label+'_all_64_offsets']=True
        guard=api.memory('SRAM',start,end-start);untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard));assert untouched>=64,('Guard',untouched)
        report.update(passed=True,native_cases=checked,ram_cells_saved=saved,stack_guard_untouched_bytes=untouched,missed_frames=read('live_missed'),music_underruns=read('music_underruns',2),music_cache_capacity=read('music_capacity',2))
        api.command('QUIT')
    except Exception as e:report['error']=repr(e);raise
    finally:
        (out/'results.json').write_text(json.dumps(report,indent=2));print(json.dumps(report),flush=True)
        if api:api.close()
        if proc and proc.poll() is None:proc.terminate();proc.wait()

if __name__=='__main__':main()
