"""CUzeBox JSON debug API; adapted from Gauntlet/tools/check_emulator.py."""
import json,os,socket,time
class Api:
    def __init__(self,port,skip_frontend=True):
        self.sock=socket.create_connection(('127.0.0.1',port),timeout=3)
        self.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
        self.sock.settimeout(15);self.stream=self.sock.makefile('rb')
        self.hello=json.loads(self.stream.readline())
        self.frontend_skip=None;self.boot_pc=None
        self.cache_sram=os.environ.get('UMK3_API_SRAM_CACHE','1')!='0'
        self._paused=False;self._sram=None
    def _before(self,commands):
        # A paused AVR cannot modify SRAM. Unknown commands conservatively
        # discard the snapshot; a fresh GET_STATE must confirm the pause.
        pure=('READ_','GET_','WATCH HIT','STACK_PROBE STATUS','STACK ','CALLSTACK ')
        if any(not c.startswith(pure) for c in commands):self._paused=False;self._sram=None
    def _after(self,command,result):
        if command=='GET_STATE':
            self._paused=bool(result['paused'])
            if not self._paused:self._sram=None
    def command(self,command):
        self._before([command])
        if command.startswith('WRITE_MEM SRAM '):
            parts=command.split();address=int(parts[2])&4095;data=parts[3:]
            if address+len(data)>4096:
                n=4096-address
                self.command(f'WRITE_MEM SRAM {address} '+' '.join(data[:n]))
                return self.command('WRITE_MEM SRAM 0 '+' '.join(data[n:]))
        self.sock.sendall((command+'\n').encode())
        result=json.loads(self.stream.readline())
        if not result.get('ok'):raise RuntimeError((command,result))
        self._after(command,result)
        if command.startswith('LOAD_ROM ') and self.frontend_skip is not None:
            if self.boot_pc is not None:
                self.command(f'RUN_TO {self.boot_pc}');self.wait()
            self.command(f'WRITE_MEM SRAM {self.frontend_skip} 0')
        return result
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
        commands=list(commands)
        self._before(commands)
        self.sock.sendall(('\n'.join(commands)+'\n').encode())
        results=[json.loads(self.stream.readline()) for _ in commands]
        for command,result in zip(commands,results):
            if not result.get('ok'):raise RuntimeError((command,result))
            self._after(command,result)
        return results
    def wait(self):
        end=time.monotonic()+120
        while time.monotonic()<end:
            state=self.command('GET_STATE')
            if state['paused']:return
            time.sleep(.002)
        raise TimeoutError('Emulator did not pause')
    def frames(self,n):
        self.command(f'RUN_FRAMES {n}');self.wait()
    def memory(self,region,address,size):
        if region=='SRAM' and self.cache_sram and self._paused and size<=4096:
            if self._sram is None:self._sram=self._memory('SRAM',0,4096)
            address&=4095
            if address+size<=4096:return self._sram[address:address+size]
            n=4096-address;return self._sram[address:]+self._sram[:size-n]
        return self._memory(region,address,size)
    def _memory(self,region,address,size):
        if region=='SRAM':
            address &= 4095
            if address+size>4096:
                n=4096-address
                return self._memory(region,address,n)+self._memory(region,0,size-n)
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
