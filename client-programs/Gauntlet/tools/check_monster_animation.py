"""NES bank-clock reference and real AVR blocked-monster rendering checks."""
import hashlib,json,shutil,socket,struct,subprocess,sys,time,zlib
import check_emulator as em
from check_emulator import Api,ROOT,OUT
from level_animation import SOURCE,DESTINATION,SIZE

def reference():
    sys.path.insert(0,str(ROOT/'build/python'))
    from py65.devices.mpu6502 import MPU
    rom=(ROOT/'assets/Gauntlet (USA).nes').read_bytes()
    memory=list((ROOT/'build/characters/right-game.cpu').read_bytes())
    memory[0x8000:0xc000]=rom[16:16+16384]
    cases=0
    for clock in range(256):
        for second in range(256):
            cpu=MPU(memory=memory.copy());cpu.pc=0x8129
            cpu.memory[10:13]=[clock,6,second]
            while cpu.pc!=0x8155:cpu.step()
            flip=clock==1
            assert cpu.memory[10]==(10 if flip else (clock-1)&255)
            assert cpu.memory[11]==(6^flip)
            assert cpu.memory[12]==(second^(flip and second<14))
            cases+=1
    return cases

def main():
    reference_cases=reference()
    folder=ROOT/'build/monster-animation/blocked';folder.mkdir(parents=True,exist_ok=True)
    sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    image=bytearray((OUT/'GAUNT128.UZE').read_bytes())
    # Isolated production NativeActor calls, using the main loop's real stack.
    struct.pack_into('<HH',image,512+sym['PlayerSpritesDraw'],0x940c,sym['NativeActor']//2)
    size=struct.unpack_from('<I',image,8)[0]
    struct.pack_into('<I',image,334,zlib.crc32(image[512:512+size]))
    (folder/'GAUNT128.UZE').write_bytes(image);shutil.copy2(OUT/'Gauntlet.sym',folder/'Gauntlet.sym')
    em.OUT=folder
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nResidentBootloader=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    log=(folder/'emulator.log').open('w')
    proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(folder/'GAUNT128.UZE')],cwd=folder,startupinfo=startup,stdout=log,stderr=log)
    api=None;cases=[]
    try:
        for _ in range(200):
            try:api=Api(port);break
            except OSError:time.sleep(.1)
        assert api
        def write(region,address,data):
            for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {(address+i)&4095 if region=="SRAM" else address+i} '+' '.join(map(str,data[i:i+128])))
        def put(n,v,z=1):write('SRAM',sym[n]&4095,v.to_bytes(z,'little'))
        def get(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n],z),'little')
        def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
        def finish():
            before=api.command('READ_REGS');ret=int.from_bytes(api.memory('SRAM',before['sp']+1,2),'big')
            api.command('STEP_INTO')
            api.command(f'RUN_TO {ret}');api.wait()
            after=api.command('READ_REGS')
            assert after['regs'][1]==0 and after['sp']==before['sp']+2
            assert all(after['regs'][i]==before['regs'][i] for i in (*range(2,18),28,29))
        put('gauntlet_level',9);run('PlayerSpritesDraw')
        # Safe first redirected call: nonexistent player slot, entry0.
        for r in (24,22):api.command(f'WRITE_REG R{r} 0')
        run('gauntlet_frame_ready')
        assert not get('s240_error')
        pack=(OUT/'LVL009.DAT').read_bytes()
        assert api.memory('SPIRAM',DESTINATION,SIZE)==pack[SOURCE:SOURCE+SIZE]
        put('player_enabled',0);put('monster_work_limit',0)
        put('player_px',200,2);put('player_py',180,2)
        # All surrounding cells blocked; keep the actor's footprint open.
        blocked=bytearray([1])*3840
        for y in (16,17):blocked[y*64+16:y*64+18]=b'\0\0'
        write('SPIRAM',88384,blocked);write('SPIRAM',92224,bytes(3840))
        write('SPIRAM',11840,bytes(3840))
        bitmap=bytearray([255])*128;bitmap[8*4+1]=254
        write('SPIRAM',97088+0x300,bitmap)
        codec=json.loads((ROOT/'tools/codec.json').read_text())['s240_bg_encode']
        for kind in (18,19,20,22,23):
            # Level ten has no sorcerer CHR bank. Use a real sorcerer room's
            # graphics for those cases, retaining the controlled collision map.
            source=(OUT/'LVL025.DAT').read_bytes() if kind==22 else pack
            write('SPIRAM',32,source[32:4128])
            write('SPIRAM',DESTINATION,source[SOURCE:SOURCE+SIZE])
            write('SPIRAM',107384,source[107384:107424])
            for direction in range(8):
                record=struct.pack('<6BH',16,16,kind,direction,3,1,0)
                pictures=[]
                for phase in (4,0):
                    write('SPIRAM',96064+2*8,record)
                    write('SPIRAM',15808+2,bytes([kind]))
                    write('SPIRAM',97088+0x402,bytes([kind]))
                    write('SPIRAM',97088+0x482,b'\x40')
                    write('SPIRAM',97088+0x502,b'\x40')
                    put('monster_animation_phase',phase)
                    api.command('STEP_INTO');run('PlayerSpritesDraw')
                    api.command('WRITE_REG R24 0');api.command('WRITE_REG R22 2');finish()
                    result=api.memory('SPIRAM',96064+2*8,8)
                    assert result[:5]==record[:5],(kind,direction,phase,list(result))
                    assert result[5]&5==1|phase,(kind,direction,phase,list(result))
                    family=19 if kind==23 else kind
                    art=api.memory('SPIRAM',(107384 if kind==22 else 16192+(family-18)*40)+direction*5,5)
                    picture=bytearray()
                    for q in range(4):
                        x,y=16+(q&1),16+(q>>1);cell=y*64+x
                        assert api.memory('SPIRAM',4128+cell,1)==art[q:q+1]
                        assert api.memory('SPIRAM',7968+cell,1)==bytes([art[4]|phase])
                        ref=art[q];base=DESTINATION+(ref-128)*16 if phase and ref>=128 else 32+ref*16
                        tile=api.memory('SPIRAM',base,16)
                        picture+=tile
                        for row in range(8):
                            expected=bytes(codec[v] for v in tile[row*2:row*2+2])
                            assert api.memory('SPIRAM',16384+(y*8+row)*134+x*2,2)==expected,(kind,direction,phase,q,row)
                    record=result
                    pictures.append(bytes(picture))
                    cases.append([kind,direction,phase]);run('gauntlet_frame_ready')
                assert pictures[0]!=pictures[1],(kind,direction,'alternate pose must actually change pixels')
        # Force both phases of the same reference through the real background
        # compositor. Redirect an empty NativeActor's return, then restore its
        # caller frame so the routine under test returns through the main loop.
        background_cases=0
        palette=api.memory('SRAM',sym['hero_background'],16)
        for ref in (0,127,128,129,160,192,255):
            api.command('STEP_INTO');run('PlayerSpritesDraw')
            state=api.command('READ_REGS');sp=state['sp']
            original_return=api.memory('SRAM',sp+1,2)
            background_return=(sym['SpriteBackground']//2).to_bytes(2,'big')
            write('SRAM',sp+1,background_return)
            for r in (24,22):api.command(f'WRITE_REG R{r} 0')
            run('SpriteBackground')
            write('SRAM',sym['s240_pair_lut']+153,b'\0')
            for index,phase in enumerate((0,4,4,0)):
                api.command(f'WRITE_MEM IO 93 {sp&255} {sp>>8}')
                write('SRAM',sp+1,original_return if index==3 else background_return)
                put('monster_animation_phase',phase^4)
                write('SPIRAM',4128+16*64+16,bytes([ref]))
                write('SPIRAM',7968+16*64+16,bytes([phase]))
                put('sprite_count',0)
                for reg,value in ((24,16),(22,16),(20,0)):api.command(f'WRITE_REG R{reg} {value}')
                finish()
                base=DESTINATION+(ref-128)*16 if phase and ref>=128 else 32+ref*16
                tile=api.memory('SPIRAM',base,16)
                assert api.memory('SRAM',sym['s240_pair_lut']+128,16)==tile,(ref,phase,'raw background')
                for row in range(8):
                    expected=bytes(palette[n] for v in tile[row*2:row*2+2] for n in (v>>4,v&15))
                    assert api.memory('SRAM',sym['s240_cache']+row*256,4)==expected,(ref,phase,row,'expanded background')
                background_cases+=1
            run('gauntlet_frame_ready')
        report=dict(passed=True,binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest(),
                    nes_clock_cases=reference_cases,blocked_actor_cases=len(cases),background_phase_cases=background_cases,
                    alternate_spi_bytes_verified=SIZE,bank_period=10,blocked_positions_and_directions_unchanged=True,
                    tiles_palettes_panorama_and_return_abi=True,
                    scope='Original6502 bank-clock instructions; blocked ghosts/grunts/demons/sorcerers/strong grunts in all eight facings, both phases, real AVR SPI/stamping; graphics refresh remains scheduled with the actor, not an all-actor synchronous NES bank swap.')
        (folder/'checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait();log.close()

if __name__=='__main__':main()
