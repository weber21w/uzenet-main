"""CUzeBox JSON debug API; adapted from Gauntlet/tools/check_emulator.py."""
import json,os,socket,time
class Api:
    def __init__(self,port,skip_frontend=True):
        self.sock=socket.create_connection(('127.0.0.1',port),timeout=3)
        self.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
        self.sock.settimeout(15);self.stream=self.sock.makefile('rb')
        self.hello=json.loads(self.stream.readline())
        self.frontend_skip=None;self.boot_pc=None
    def command(self,command):
        if command.startswith('WRITE_MEM SRAM '):
            parts=command.split();address=int(parts[2])&4095;data=parts[3:]
            if address+len(data)>4096:
                n=4096-address
                self.command(f'WRITE_MEM SRAM {address} '+' '.join(data[:n]))
                return self.command('WRITE_MEM SRAM 0 '+' '.join(data[n:]))
        self.sock.sendall((command+'\n').encode())
        result=json.loads(self.stream.readline())
        if not result.get('ok'):raise RuntimeError((command,result))
        if command.startswith('LOAD_ROM ') and self.frontend_skip is not None:
            if self.boot_pc is not None:
                self.command(f'RUN_TO {self.boot_pc}');self.wait()
            self.command(f'WRITE_MEM SRAM {self.frontend_skip} 0')
        return result
    def combat_framebuffer(self,symbols,verify_scanout=False):
        """Read the 160x128 viewport from the retained 256-pixel combat rows."""
        bank=self.memory('SRAM',symbols['walk_front']&4095,1)[0]
        camera=self.memory('SRAM',(symbols['buffer_camera']+bank-61)&4095,1)[0]
        assert bank in (61,62) and camera<=96 and camera%2==0,(bank,camera)
        from pathlib import Path
        if not hasattr(self,'_combat_row_rules'):
            out=Path(__file__).resolve().parents[1]/'build/actors'
            header=(out/'scroll_assets.h').read_text()
            self._combat_row_rules=json.loads(header[header.index('={')+1:header.rindex(';')].replace('{','[').replace('}',']'))
            self._direct_world=json.loads((out/'world-fast.json').read_text()) if 'direct_rows' in symbols else None
        stage=self.memory('SRAM',(symbols['buffer_stage']+bank-61)&4095,1)[0]
        offsets=[]
        for y,info in enumerate(self._combat_row_rules[stage]):
            rate=(info&15) if info>>8==1 else (info>>4)&15
            if self._direct_world:rate=min(4,self._direct_world['scroll_rates_q4'][stage][0][y]//4)
            offset=0 if 2<=y<=9 else (int((camera-48)*rate/4)+rate*12)//2
            assert 0<=offset<=48,(stage,y,offset)
            offsets.append(y*128+offset)
        addresses=[bank*65536+a for a in offsets]
        if self._direct_world:
            meta=self._direct_world;stage_data=meta['stages'][stage];desc=stage_data['layers'][0]
            direct=self.memory('SRAM',(symbols['direct_rows']+(bank-61)*16)&4095,16)
            phase=int.from_bytes(self.memory('SRAM',symbols['mk_stage_shown']&4095,2),'little')
            cloud=self.memory('SRAM',(symbols['buffer_world_cloud']+bank-61)&4095,1)[0]
            for y in range(128):
                if not direct[y//8]&(1<<(y%8)):continue
                shift=48+int((camera-48)*meta['scroll_rates_q4'][stage][0][y]/16)
                if stage==2 and 18<=y<78:shift+=cloud*(4 if y<41 else 3 if y<64 else 2)
                base=desc['animation']+desc['sequence'][phase]*desc['frame_bytes']+(y-desc['top'])*208 if desc['top']<=y<desc['bottom'] else desc['base']+y*208
                addresses[y]=meta['slot']+base+(shift&254)//2
        if verify_scanout:
            table=self.memory('SRAM',symbols['walk_scanrows']&4095,387)
            assert [int.from_bytes(table[y*3:y*3+3],'big') for y in range(128)]==addresses,'combat scanout addresses'
        raw=self.memory('SPIRAM',bank*65536,16384)
        if self._direct_world:
            scenery=self.memory('SPIRAM',meta['slot'],stage_data['bytes'])
            return b''.join(raw[a-bank*65536:a-bank*65536+80] if a>=bank*65536 else scenery[a-meta['slot']:a-meta['slot']+80] for a in addresses)
        return b''.join(raw[a:a+80] for a in offsets)
    def combat_boot(self,symbols):
        """Isolate combat fixtures; selection itself is exercised separately."""
        if 'walk_frontend' not in symbols:return
        self.frontend_skip=symbols['game_campaign']&4095
        self.boot_pc=symbols['walk_frontend']//2
        self.command(f'RUN_TO {self.boot_pc}');self.wait()
        self.command(f'WRITE_MEM SRAM {self.frontend_skip} 0')
    def fight_ready(self,symbols):
        """Wait through real opening cards, then let both buffers erase them."""
        self.command('STEP_INTO');self.command(f'RUN_TO {symbols["mk_fight_ready"]//2}');self.wait()
        for _ in range(12):
            self.command('STEP_INTO');self.command(f'RUN_TO {symbols["mk_presented"]//2}');self.wait()
    def commands(self,commands):
        """Pipeline bounded read batches; CUzeBox queues replies in 64 KiB."""
        self.sock.sendall(('\n'.join(commands)+'\n').encode())
        results=[json.loads(self.stream.readline()) for _ in commands]
        for command,result in zip(commands,results):
            if not result.get('ok'):raise RuntimeError((command,result))
        return results
    def fixture_roster(self):
        """Synthetic combat tests swap fighters directly without a match load.

        Explicitly supply their whole test cast. Real selection, campaign,
        networking and selective-load checks must not call this helper.
        """
        from pathlib import Path
        data=(Path(__file__).resolve().parents[1]/'build/actors/MK.DAT').read_bytes()
        for start in range(0,len(data),8*128):
            self.commands([f'WRITE_MEM SPIRAM {a} '+' '.join(map(str,data[a:a+128]))
                           for a in range(start,min(start+8*128,len(data)),128)])
    def fixture_fatalities(self,player,opponent):
        """Synthetic finisher tests: install the same selected-match cache as Load()."""
        import json,struct
        from pathlib import Path
        out=Path(__file__).resolve().parents[1]/'build/actors'
        bundle=json.loads((out/'fatal-cache.json').read_text())['bundles'][player*7+opponent]
        with (out/'FATAL.DAT').open('rb') as f:f.seek(bundle['offset']);data=f.read(bundle['bytes'])
        mapping=json.loads((out/'fighter-load-map.json').read_text())
        mask=128|(1<<player)|(1<<opponent);sector=0;pages=[];at=0
        for count,owner in mapping['runs']:
            if not owner&mask:
                for physical in range(sector,sector+count):
                    if at==len(data):break
                    self.commands([f'WRITE_MEM SPIRAM {physical*512+k} '+' '.join(map(str,data[at+k:at+k+128])) for k in range(0,512,128)])
                    pages.append(physical);at+=512
            sector+=count
        assert at==len(data)
        table=struct.pack('<'+'H'*len(pages),*pages)
        for at in range(0,len(table),128):self.command(f'WRITE_MEM SPIRAM {63*65536+16384+at} '+' '.join(map(str,table[at:at+128])))
    def wait(self):
        timeout=float(os.environ.get('MK_EMULATOR_WAIT_SECONDS','120'))
        end=time.monotonic()+timeout
        while time.monotonic()<end:
            state=self.command('GET_STATE')
            if state['paused']:return
            time.sleep(.02)
        raise TimeoutError(f'Emulator did not pause within {timeout:g} seconds')
    def frames(self,n):
        self.command(f'RUN_FRAMES {n}');self.wait()
    def memory(self,region,address,size):
        if region=='SRAM':
            address &= 4095
            if address+size>4096:
                n=4096-address
                return self.memory(region,address,n)+self.memory(region,0,size-n)
        result=bytearray()
        while len(result)<size:
            chunks=range(len(result),min(size,len(result)+8*256),256)
            for response in self.commands([f'READ_MEM {region} {address+p} {min(256,size-p)}' for p in chunks]):
                if not response['values']:raise RuntimeError('Empty memory response')
                result.extend(response['values'])
        return bytes(result)
    def screenshot(self,path):
        info=self.command('SCREENSHOT_CAPTURE');data=bytearray()
        while len(data)<info['size']:
            chunks=range(len(data),min(info['size'],len(data)+3*4096),4096)
            for response in self.commands([f'SCREENSHOT_READ {p} 4096' for p in chunks]):
                data.extend(response['values'])
        path.write_bytes(data);self.command('SCREENSHOT_CLEAR')
    def close(self):
        self.stream.close();self.sock.close()
