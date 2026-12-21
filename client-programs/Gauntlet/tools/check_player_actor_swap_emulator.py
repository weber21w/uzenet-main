"""Compare complete live player contexts, untouched globals, ABI and cycles."""
import hashlib,json,shutil,socket,struct,subprocess,time,zlib
import check_emulator as em
from check_emulator import Api,ROOT,OUT

FIELDS=[('player_px',0,2),('player_py',2,2),('player_health',4,2),('player_treasure',6,2),
 ('player_moves',8,2),('s240_x',10,2),('s240_y',12,2),('player_x',14,1),('player_y',15,1),
 ('player_direction',16,1),('player_keys',17,1),('player_bombs',18,1),('player_pose',19,1),
 ('player_attack',20,1),('player_invulnerable',21,1),('player_dirty',22,1),('bomb_held',23,1),
 ('player_firing',24,1),('player_rank',25,1),('player_notice',26,1),('player_exit',27,1),
 ('player_class',28,1),('player_upgrades',29,1),('player_teleport',30,1),('player_repellent',31,1),
 ('player_repellent_time',32,1)]
def capture(firmware,label,entry):
    folder=ROOT/'build/actor-dispatch'/label;folder.mkdir(exist_ok=True)
    for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(firmware/name,folder/name)
    em.OUT=folder
    sym={v[2]:int(v[0],16) for line in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    rom=bytearray((folder/'GAUNT128.UZE').read_bytes())
    struct.pack_into('<HH',rom,512+sym['PlayerSpritesDraw'],0x940c,sym[entry]//2)
    n=struct.unpack_from('<I',rom,8)[0];struct.pack_into('<I',rom,334,zlib.crc32(rom[512:512+n]))
    (folder/'GAUNT128.UZE').write_bytes(rom)
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nResidentBootloader=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    log=(folder/'emulator.log').open('w')
    proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(folder/'GAUNT128.UZE')],cwd=folder,startupinfo=startup,stdout=log,stderr=log)
    api=None;cases=[];cycles=[];guards=[]
    try:
        for _ in range(200):
            try:api=Api(port);break
            except OSError:time.sleep(.1)
        assert api
        def ram(address,data):
            for i in range(0,len(data),128):api.command(f'WRITE_MEM SRAM {(address+i)&4095} '+' '.join(map(str,data[i:i+128])))
        def put(name,v):ram(sym[name],bytes([v]))
        def run(name):api.command(f'RUN_TO {sym[name]//2}');api.wait()
        run('PlayerSpritesDraw')
        # A same-content initial swap keeps boot/gameplay state intact.
        initial=bytearray(33)
        for name,offset,size in FIELDS:initial[offset:offset+size]=api.memory('SRAM',sym[name],size)
        ram(sym['other'],initial);run('gauntlet_frame_ready')
        put('monster_paused',2);put('player_enabled',0);put('s240_busy',1)
        api.command('STEP_INTO');run(entry)
        sp=api.command('READ_REGS')['sp']
        start=sym['__data_start']&65535;end=sym['__bss_end']&65535
        original=api.memory('SRAM',start,end-start);other=(sym['other']&65535)-start
        spi_hash=hashlib.sha256(api.memory('SPIRAM',0,131072)).hexdigest()
        for index in range(16):
            interrupts=index>=8;seed=index&255
            primary=bytes((seed*29+i*37)&255 for i in range(33))
            secondary=bytes((seed*17+i*53)&255 for i in range(33))
            # Equal unused bytes make full and subset outputs comparable.
            active={0,1,2,3,4,5,14,15,21,22,28,29,31}
            primary=bytes(primary[i] if i in active else secondary[i] for i in range(33))
            staged=bytearray(original);expected=bytearray(original)
            staged[other:other+33]=secondary;expected[other:other+33]=primary
            for name,offset,size in FIELDS:
                address=(sym[name]&65535)-start
                staged[address:address+size]=primary[offset:offset+size]
                expected[address:address+size]=secondary[offset:offset+size]
            ram(start,staged)
            # Chain RET back to this entry, rewinding only the test's SP.
            # No gameplay executes between arbitrary context-byte cases.
            api.command(f'WRITE_MEM IO 93 {sp&255} {sp>>8}')
            ram(end,bytes([165])*(sp+1-end))
            ram(sp+1,(sym[entry]//2).to_bytes(2,'big'))
            sreg=api.command('READ_REGS')['sreg'];api.command(f'WRITE_MEM IO 95 {sreg|128 if interrupts else sreg&127}')
            before=api.command('READ_REGS');api.command('STEP_INTO');run(entry);after=api.command('READ_REGS')
            assert after['regs'][1]==0 and after['sp']==sp+2
            assert all(after['regs'][i]==before['regs'][i] for i in (*range(2,18),28,29)),(index,'ABI')
            actual=api.memory('SRAM',start,end-start)
            if not interrupts:assert actual==expected,(index,'unrelated globals or context mismatch')
            context=b''.join(actual[(sym[name]&65535)-start:(sym[name]&65535)-start+size] for name,offset,size in FIELDS)
            context+=actual[other:other+33]
            assert context==secondary+primary,(index,'context bytes')
            cases.append(context.hex())
            guard=api.memory('SRAM',end,sp+1-end);untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard));assert untouched>=32
            if not interrupts:
                cycles.append(after['cycle']-before['cycle']);guards.append(untouched)
        assert hashlib.sha256(api.memory('SPIRAM',0,131072)).hexdigest()==spi_hash,'PlayerSwap wrote SPI RAM'
        return cases,cycles,min(guards)
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait();log.close()

before,old,old_guard=capture(ROOT/'build/actor-dispatch/before','swap-before','PlayerSwap')
after,new,new_guard=capture(OUT,'swap-after','PlayerActorSwap')
assert before==after
saved=[a-b for a,b in zip(old,new)]
report=dict(passed=True,cases=len(after),timed_cases=len(saved),before_cycles=old,after_cycles=new,
 cycles_saved=dict(min=min(saved),max=max(saved),average=sum(saved)/len(saved)),
 before_stack_guard=old_guard,after_stack_guard=new_guard,
 scope='Actor subset versus full swap with unused fields equal; all33 live context bytes on both sides, 16 patterned context pairs, unchanged other globals in ISR-free calls, untouched full128KiB SPI, return SP/r1/callee-saved ABI;8 timed calls plus8 with interrupts. Fixture-only drawing redirect and self-return chain avoid gameplay between arbitrary contexts.')
(ROOT/'build/actor-dispatch/swap-emulator.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ('before_cycles','after_cycles')},indent=2))
