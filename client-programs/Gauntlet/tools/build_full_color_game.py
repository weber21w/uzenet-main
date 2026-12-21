"""Build the separate 256K game without mutating default/ build products.

Reuse the normal Makefile's exact source/flag choices through a dry run, then
compile into an isolated directory. No emulator executable is copied.
"""
import os,argparse,concurrent.futures,hashlib,json,re,shlex,shutil,struct,subprocess
from pathlib import Path
from level_compression import crc16
from full_color_scene_asset import append_scene,append_art,art_record
import make_support

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/full-color-256k/game'
EXPERIMENT=ROOT/'experiments/full-color'
PYTHON=__import__('sys').executable


def linux(value):
    value=re.sub(r'([A-Za-z]):/',lambda m:'/mnt/'+m[1].lower()+'/',value.replace('\\','/'))
    return re.sub(r'(^|=|-I)/([a-z])/',lambda m:m[1]+'/mnt/'+m[2]+'/',value)


def avr(*args):
    return ['wsl','--exec',*(linux(v) for v in args)] if os.name=='nt' else list(args)


def relative(path):return path.relative_to(ROOT/'default').as_posix() if path.is_relative_to(ROOT/'default') else '../'+path.relative_to(ROOT).as_posix()


def main():
    parser=argparse.ArgumentParser();parser.add_argument('--force',action='store_true');parser.add_argument('--test-preset',type=int,choices=(0,1),default=0)
    parser.add_argument('--jobs',type=int,default=4)
    parser.add_argument('--no-picture-reuse',action='store_true',help='Force full world redraws for renderer comparisons')
    parser.add_argument('--uzenet-fw',type=Path,default=Path(os.environ.get('UZENET_FW',
        'C:/uzenet-master/custom-firmware' if os.name=='nt' else ROOT.parents[2]/'uzenet-master/custom-firmware')))
    options=parser.parse_args()
    OUT.mkdir(parents=True,exist_ok=True)
    normal=ROOT/'default/GAUNT128.UZE';original_hash=hashlib.sha256(normal.read_bytes()).hexdigest()
    scene_path=ROOT/'build/full-color-256k/word-assets/FCLEVEL.DAT'
    if not scene_path.is_file():raise RuntimeError('Build word-assets first')
    # Merge's nibble lookup requires the current table alignment. Refresh
    # generated assembly even when reusing existing audited scene assets.
    from full_color_word_assets import export_tables
    scene=scene_path.read_bytes()
    if export_tables(scene)!=scene:raise RuntimeError('Rebuild word-assets: atlas/palette identity changed')
    extra=' '.join(('-DGAUNTLET_COLOR_WORDS=1','-DGAUNTLET_FULL_COLOR=0','-DFC_WORD_KERNEL_FRAME=1',
        '-DFC_WORD_GAME=1',f'-DFC_WORD_PICTURE_REUSE={int(not options.no_picture_reuse)}',
        '-DFC_WORD_SCROLL=1','-DFC_WORD_HSYNC=1','-DFC_DISPATCH_CYCLES=1024','-DFC_HUD_FONT=fc_word_hud_font',
        '-include ../experiments/full-color/word-bindings.h'))
    dry=subprocess.check_output(['C:/msys/bin/make.exe' if os.name=='nt' else 'make','--no-print-directory','-n','-B','-C','default','Gauntlet.elf',
        'INCLUDE_DEPS=0','WRAP_RENDERER=0','UZENET_FW='+options.uzenet_fw.resolve().as_posix(),f'TEST_PRESET={options.test_preset}','EXTRA_CFLAGS='+extra],cwd=ROOT,text=True)
    (OUT/'make-dry-run.log').write_text(dry)
    commands=[shlex.split(line) for line in dry.splitlines() if line.startswith('"avr-gcc" ')]
    compile_commands=[cmd for cmd in commands if '-c' in cmd]
    assert len(compile_commands)>50
    flags=next(cmd for cmd in compile_commands if '../Gauntlet.c' in cmd)
    common=flags[1:flags.index('-MMD')]
    generic=['-mstrict-X','-mcall-prologues','-fno-move-loop-invariants','-fno-tree-loop-optimize','-fira-algorithm=priority']
    tasks=[];objects=[]
    for cmd in compile_commands:
        cmd=cmd[1:];source=cmd[cmd.index('-c')+1];out=OUT/Path(cmd[cmd.index('-o')+1]).name
        cmd[cmd.index('-o')+1]=relative(out)
        if Path(source).name=='nes-cache.S':cmd.insert(0,'-DNesCache=NativeNesCache')
        tasks.append((source,out,cmd));objects.append(relative(out))
    sealed={'word-frame','word-stream-line','hud-line','render-dispatch','service-frame','word-service-finish'}
    sources=['word-game.c','word-load.c','word-compose.c','word-hero-cache.c','word-view.c','word-dirty.c','word-actor.c','word-patch-monsters.c',
        'word-frame.S','word-stream-line.S','hud-line.S','hud-build.S','render-dispatch.S','service-frame.S',
        'word-service-finish.S','word-lut-load.S','word-tile-write.S','word-restore-rows.S','word-restore-mask.S','word-blend-keys.S','word-row-keys.S','word-row-io.S','word-merge.S',
        'word-find.S','word-colors.S','word-encode.S','word-actor-blit.S','word-actor-floor.S','word-occupied-pair.S','word-monsters.S','word-compare.S','word-patch-masks.S','word-nes-cache.S']
    for name in sources:
        source=EXPERIMENT/name;out=OUT/(source.stem+'.o')
        tail=['-x','assembler-with-cpp'] if source.suffix=='.S' else generic
        if source.stem in sealed:tail+=['-include','../fixed-raster-calls.h']
        tasks.append((relative(source),out,common+['-MMD','-MP']+tail+['-c',relative(source),'-o',relative(out)]));objects.append(relative(out))
    # Native HUD glyphs plus the existing five-column alphabet and percent.
    font=json.loads((ROOT/'tools/hud_font.json').read_text())
    source=(ROOT/'Gauntlet.c').read_text()
    columns=re.search(r'error_font\[26\]\[5\] PROGMEM=\{(.*?)\};',source,re.S)[1]
    letters=[list(map(int,row.split(','))) for row in re.findall(r'\{([^}]+)\}',columns)]
    assert len(letters)==26
    font += [[sum(((row[x]>>y)&1)<<(6-x) for x in range(5)) for y in range(7)]+[0] for row in letters]
    font += [[0x62,0x64,0x08,0x10,0x20,0x4c,0x8c,0]]
    atlas=(ROOT/'build/full-color-256k/ATLAS4.DAT').read_bytes()
    generated=OUT/'word-data.S'
    generated.write_text('.section .progmem.data.word_game,"a",@progbits\n.global fc_word_hud_font\nfc_word_hud_font:\n.byte '+
        ','.join(str(v) for row in font for v in row)+'\n.global fc_word_atlas_crc\nfc_word_atlas_crc:\n.word '+str(crc16(atlas))+'\n')
    for source in (generated,ROOT/'build/full-color-256k/word-assets/palette.S'):
        out=OUT/(source.stem+'.o');tasks.append((relative(source),out,common+['-c',relative(source),'-o',relative(out)]));objects.append(relative(out))
    def compile_one(task):
        source,out,args=task;stamp=out.with_suffix('.command.json');dependencies=[ROOT/'default'/source]
        dep=out.with_suffix('.d')
        if dep.exists():
            text=dep.read_text().replace('\\\n',' ')
            names=text.split(':',1)[1].split()
            for name in names:
                if name.endswith(':'):continue
                if name.startswith('/mnt/c/'):path=Path('C:/'+name[7:])
                elif name.startswith('/'):path=Path(name)
                else:path=ROOT/'default'/name
                if path.is_file():dependencies.append(path)
        fingerprint=hashlib.sha256(json.dumps(args).encode()+b''.join(p.read_bytes() for p in dependencies if p.is_file())).hexdigest()
        if not options.force and out.exists() and stamp.exists() and stamp.read_text()==fingerprint:return source+' (cached)'
        run=subprocess.run(avr('avr-gcc',*args),cwd=ROOT/'default',text=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
        if run.returncode:raise RuntimeError(source+'\n'+run.stdout)
        # Recompute dependencies next time, rather than trusting a source-only
        # stamp from the first compile where its .d file did not exist yet.
        if dep.exists() and len(dependencies)==1:stamp.unlink(missing_ok=True)
        else:stamp.write_text(fingerprint)
        return source
    with concurrent.futures.ThreadPoolExecutor(max_workers=options.jobs) as pool:
        for message in pool.map(compile_one,tasks):print('Compiled',message,flush=True)
    link=['avr-gcc','-mmcu=atmega644','-Wl,--relax','-Wl,--gc-sections',
        '-Wl,-Map='+relative(OUT/'Gauntlet.map'),'-Wl,-T,foreground-layout.ld','-Wl,--section-start=.data=0x800e00',
        *objects,'-o',relative(OUT/'Gauntlet.elf')]
    subprocess.run(avr(*link),cwd=ROOT/'default',check=True)
    for tool_args,output in ((['avr-nm','-n',relative(OUT/'Gauntlet.elf')],OUT/'Gauntlet.sym'),):
        output.write_text(subprocess.check_output(avr(*tool_args),cwd=ROOT/'default',text=True))
    sizes=subprocess.check_output(avr('avr-size','-A',relative(OUT/'Gauntlet.elf')),cwd=ROOT/'default',text=True)
    values={name:int(size) for name,size in re.findall(r'^(\.\w+)\s+(\d+)\s+',sizes,re.M)}
    flash=values.get('.text',0)+values.get('.data',0);ram=sum(values.get(k,0) for k in ('.video','.data','.bss','.noinit'))
    report=dict(flash=flash,flash_limit=61440,static_sram=ram,stack_bytes=4096-ram,test_preset=options.test_preset,
        normal_sha256=original_hash,picture_reuse=not options.no_picture_reuse,
        scope='Integrated experimental build; separate runtime report is keyed by cartridge SHA256')
    (OUT/'build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
    if flash>61440 or ram>4096:raise RuntimeError('Integrated build exceeds memory budget; no cartridge packaged')
    subprocess.run(avr('avr-objcopy','-O','binary','-R','.eeprom',relative(OUT/'Gauntlet.elf'),relative(OUT/'Gauntlet.bin')),cwd=ROOT/'default',check=True)
    from uze_assets import ASSETS
    for name in ASSETS:
        if name!='SAVES.DAT':shutil.copy2(ROOT/'default'/name,OUT/name)
    (OUT/'.bl5-config').write_text('1\n')
    make_support.main(['pack',str(OUT/'Gauntlet.bin'),str(OUT/'GAUNT256.UZE'),'Gauntlet'])
    image=append_art(append_scene((OUT/'GAUNT256.UZE').read_bytes(),(ROOT/'build/full-color-256k/word-assets/FCLEVEL.DAT').read_bytes()),art_record(atlas))
    image=bytearray(image);image[14:46]=bytes(32);image[14:27]=b'Gauntlet 256K'
    # Verify both experimental entries, every retained source asset and the
    # resident loader's 16-bit sector bound before offering the cartridge.
    from uze_assets import FIRST_SECTOR
    import zlib
    assert zlib.crc32(image[512:512+len((OUT/'Gauntlet.bin').read_bytes())])==struct.unpack_from('<I',image,334)[0]
    assert len(image)==FIRST_SECTOR*512+struct.unpack_from('<I',image,405)[0]
    assert len(image)//512<=65535,'256K asset catalog exceeds BL5 sector addressing'
    cursor=(FIRST_SECTOR+1)*512
    for index,name in enumerate((*ASSETS,'FCLEVEL.DAT','FCART.DAT'),1):
        entry=FIRST_SECTOR*512+index*32
        assert image[entry:entry+13].split(b'\0')[0]==name.encode('ascii')
        size,sector=struct.unpack_from('<II',image,entry+16)
        assert sector*512==cursor and cursor+size<=len(image)
        if name=='FCLEVEL.DAT':data=(ROOT/'build/full-color-256k/word-assets/FCLEVEL.DAT').read_bytes()
        elif name=='FCART.DAT':data=art_record(atlas)
        elif name=='SAVES.DAT':data=image[cursor:cursor+size];assert size==3072
        else:data=(OUT/name).read_bytes()
        assert image[cursor:cursor+size]==data,name
        padded=(size+511)//512*512
        assert image[cursor+size:cursor+padded]==bytes(padded-size),(name,'padding')
        cursor+=padded
    assert cursor==len(image)
    (OUT/'GAUNT256.UZE').write_bytes(image)
    report.update(cartridge_bytes=len(image),catalog_assets=13,cartridge_sha256=hashlib.sha256(image).hexdigest())
    (OUT/'build.json').write_text(json.dumps(report,indent=2)+'\n')
    assert hashlib.sha256(normal.read_bytes()).hexdigest()==original_hash,'Normal cartridge changed'
    print('Packaged',OUT/'GAUNT256.UZE',flush=True)


if __name__=='__main__':main()
