"""Small CUzeBox JSON debug client, adapted from the SFA2 test client."""
import json,socket,time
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
            if len(data)>256:
                self.command(f'WRITE_MEM SRAM {address} '+' '.join(data[:256]))
                return self.command(f'WRITE_MEM SRAM {address+256} '+' '.join(data[256:]))
            if address+len(data)>4096:
                n=4096-address
                self.command(f'WRITE_MEM SRAM {address} '+' '.join(data[:n]))
                return self.command('WRITE_MEM SRAM 0 '+' '.join(data[n:]))
            parts[2]=str(address);command=' '.join(parts)
        self.sock.sendall((command+'\n').encode())
        result=json.loads(self.stream.readline())
        if not result.get('ok'):raise RuntimeError((command,result))
        if command.startswith('LOAD_ROM ') and self.frontend_skip is not None:
            if self.boot_pc is not None:
                self.command(f'RUN_TO {self.boot_pc}');self.wait()
            self.command(f'WRITE_MEM SRAM {self.frontend_skip} 0')
        return result
    def commands(self,commands):
        """Pipeline bounded read batches; CUzeBox queues replies in 64 KiB."""
        self.sock.sendall(('\n'.join(commands)+'\n').encode())
        results=[]
        for _ in commands:
            # Avoid delayed ACK stalls between short pipelined debug replies.
            # This changes host transport latency, never emulated AVR cycles.
            if hasattr(socket,'TCP_QUICKACK'):
                self.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_QUICKACK,1)
            results.append(json.loads(self.stream.readline()))
        for command,result in zip(commands,results):
            if not result.get('ok'):raise RuntimeError((command,result))
        return results
    def wait(self,timeout=45):
        end=time.monotonic()+timeout
        while time.monotonic()<end:
            state=self.command('GET_STATE')
            if state['paused']:return
            time.sleep(.002)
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
    def screenshot(self,path):
        info=self.command('SCREENSHOT_CAPTURE');data=bytearray()
        while len(data)<info['size']:
            chunks=range(len(data),min(info['size'],len(data)+3*4096),4096)
            for response in self.commands([f'SCREENSHOT_READ {p} 4096' for p in chunks]):
                data.extend(response['values'])
        path.write_bytes(data);self.command('SCREENSHOT_CLEAR')
    def close(self):
        self.stream.close();self.sock.close()
