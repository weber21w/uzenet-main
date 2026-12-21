"""CUzeBox JSON debug API; adapted from Gauntlet/tools/check_emulator.py."""
import json,socket,time
class Api:
    def __init__(self,port,skip_frontend=True):
        self.sock=socket.create_connection(('127.0.0.1',port),timeout=3)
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
        if command.startswith('LOAD_ROM ') and self.boot_pc is not None:
            self.command(f'RUN_TO {self.boot_pc}');self.wait()
            if self.frontend_skip is not None:self.command(f'WRITE_MEM SRAM {self.frontend_skip} 0')
        return result
    def combat_boot(self,symbols):
        """Isolate combat fixtures; selection itself is exercised separately."""
        if 'walk_frontend' not in symbols:return
        # The streaming boot gate precedes SD loading now; it may already have
        # executed before the debugger connects. Restart paused deterministically.
        self.command('LOAD_ROM WAIT '+self.command('GET_ROM_INFO')['path'])
        # Samurai Shodown builds have no campaign flag to clear.
        self.frontend_skip=symbols['game_campaign']&4095 if 'game_campaign' in symbols else None
        self.boot_pc=symbols['walk_frontend']//2
        self.command(f'RUN_TO {self.boot_pc}');self.wait()
        if self.frontend_skip is not None:self.command(f'WRITE_MEM SRAM {self.frontend_skip} 0')
    def commands(self,commands):
        """Pipeline bounded read batches; CUzeBox queues replies in 64 KiB."""
        self.sock.sendall(('\n'.join(commands)+'\n').encode())
        results=[json.loads(self.stream.readline()) for _ in commands]
        for command,result in zip(commands,results):
            if not result.get('ok'):raise RuntimeError((command,result))
        return results
    def wait(self,timeout=45):
        # Poll fast at first: most runs end within a few milliseconds, and a
        # fixed 20 ms sleep made every short step cost a whole sleep.
        end=time.monotonic()+timeout;delay=.0005
        while time.monotonic()<end:
            state=self.command('GET_STATE')
            if state['paused']:return
            time.sleep(delay);delay=min(delay*1.5,.02)
        raise TimeoutError('Emulator did not pause')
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
    def reads(self,specs,extra=()):
        """Several (region, address, size) reads in as few round trips as fit.

        A paused headless CUzeBox answers once per 5 ms loop, so one read per
        round trip made every console check wait on that loop. extra commands
        (writes, steps) go first in the same batch."""
        commands=list(extra);sizes=[0]*len(commands)
        for region,address,size in specs:
            parts=[]
            if region=='SRAM':
                address&=4095
                if address+size>4096:parts=[(address,4096-address),(0,size-(4096-address))]
            for a,n in parts or [(address,size)]:
                for p in range(0,n,256):
                    commands.append(f'READ_MEM {region} {a+p} {min(256,n-p)}');sizes.append(min(256,n-p))
        # CUzeBox answers at most 8 pipelined commands (more are dropped), and
        # replies share a 64 KiB queue (up to 5 bytes a value): batch by both.
        results=[];start=0
        while start<len(commands):
            end=start;budget=0
            while end<len(commands) and end-start<8 and (end==start or budget+sizes[end]*5+64<=24000):budget+=sizes[end]*5+64;end+=1
            results+=self.commands(commands[start:end]);start=end
        results=results[len(extra):];out=[];k=0
        for region,address,size in specs:
            data=bytearray()
            while len(data)<size:
                values=results[k]['values'];k+=1
                if not values:raise RuntimeError('Empty memory response')
                data.extend(values)
            out.append(bytes(data))
        return out
    def screenshot(self,path):
        info=self.command('SCREENSHOT_CAPTURE');data=bytearray()
        while len(data)<info['size']:
            chunks=range(len(data),min(info['size'],len(data)+3*4096),4096)
            for response in self.commands([f'SCREENSHOT_READ {p} 4096' for p in chunks]):
                data.extend(response['values'])
        path.write_bytes(data);self.command('SCREENSHOT_CLEAR')
    def close(self):
        self.stream.close();self.sock.close()
