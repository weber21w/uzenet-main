"""Native CUzeboxEx command client; uses isolated config/data and owned processes."""
from contextlib import contextmanager
from pathlib import Path
import hashlib
import json
import os
import socket
import subprocess
import tempfile
import time


class Session:
    def __init__(self,connection,elf):
        self.connection=connection
        connection.settimeout(60)
        connection.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
        self.reader=connection.makefile('rb')
        self.hello=json.loads(self.reader.readline())
        self.elf=Path(elf)
        self.elf_sha256=hashlib.sha256(self.elf.read_bytes()).hexdigest()
        self.symbols={name:int(address,16) for address,kind,name in
            (line.split() for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(line.split())==3)}

    def command(self,value):
        return self.commands([value])[0]

    def commands(self,values,pipelined_reads=False):
        """Keep the API's request/response ordering for a group of reads."""
        results=[]
        # Eight <=256-byte memory replies fit well inside the API's 64 KiB
        # transmit buffer. Only independent memory reads may be pipelined;
        # run control and writes keep their request/response barriers.
        batch_size=8 if pipelined_reads else 1
        if pipelined_reads:
            assert all(v.startswith('READ_MEM ') and 0<int(v.split()[3])<=256 for v in values)
        for offset in range(0,len(values),batch_size):
            batch=values[offset:offset+batch_size]
            self.connection.sendall(('\n'.join(batch)+'\n').encode())
            for value in batch:
                line=self.reader.readline()
                if not line:raise RuntimeError('CUzeboxEx closed the connection')
                result=json.loads(line)
                if not result.get('ok'):raise RuntimeError(f'{value}: {result}')
                results.append(result)
        return results

    def read_many(self,areas):
        requests=[];owners=[];result={name:[] for name,length in areas}
        for name,length in areas:
            address=(self.symbols[name]-0x800000)&4095
            while length:
                count=min(256,length,4096-address)
                requests.append(f'READ_MEM SRAM {address} {count}');owners.append((name,count))
                address=(address+count)&4095;length-=count
        for (name,count),reply in zip(owners,self.commands(requests,pipelined_reads=True)):
            assert len(reply['values'])==count
            result[name].extend(reply['values'])
        return result

    def read(self,region,address,length):
        data=[]
        while len(data)<length:
            count=min(256,length-len(data))
            block=self.command(f'READ_MEM {region} {address+len(data)} {count}')['values']
            assert len(block)==count,'Incomplete memory read'
            data.extend(block)
        return data

    def memory(self,name,length=1):
        return self.read_sram(self.symbols[name]-0x800000,length)

    def read_sram(self,address,length):
        address&=4095
        data=[]
        while len(data)<length:
            count=min(256,length-len(data),4096-address)
            data.extend(self.read('SRAM',address,count))
            address=(address+count)&4095
        return data

    def write(self,name,values):
        self.write_sram(self.symbols[name]-0x800000,values)

    def write_sram(self,address,values):
        address&=4095
        offset=0
        while offset<len(values):
            count=min(256,len(values)-offset,4096-address)
            reply=self.command(f'WRITE_MEM SRAM {address} '+' '.join(map(str,values[offset:offset+count])))
            assert reply['written']==count
            address=(address+count)&4095;offset+=count

    def wait_paused(self,condition):
        deadline=time.monotonic()+180
        while time.monotonic()<deadline:
            registers=self.command('READ_REGS')
            if condition(registers) and self.command('GET_STATE')['paused']:return registers
            time.sleep(.002)
        raise RuntimeError('Run control did not reach its target')

    def run_to(self,name):
        pc=self.symbols[name]//2
        self.command(f'RUN_TO {pc}')
        # CUzeBox fetch/debug logic masks the word PC to 15 bits. Early
        # startup stops can expose internal upper bits through READ_REGS.
        return self.wait_paused(lambda r:(r['pc']&0x7fff)==pc)

    def step_out(self):
        before=self.command('READ_REGS')
        self.command('STEP_OUT')
        return self.wait_paused(lambda r:r['sp']==before['sp']+2)

    def frames(self,count):
        start=self.command('GET_STATE')['frame']
        self.command(f'RUN_FRAMES {count}')
        self.command(f'WAIT_FRAME {start+count} 1800')

    def boot_to_title(self,warmup=120):
        """Wait for startup presentation, then warm up the ordinary title flow."""
        for _ in range(80):
            self.frames(8)
            if self.memory('arcade_intro')[0]&128:
                self.frames(warmup)
                return
        raise RuntimeError('Startup did not reach the title within 640 fields')

    def snapshot(self,path):
        data={'values':self.read('SRAM',0,4096),'symbols':self.symbols,'elf_sha256':self.elf_sha256}
        Path(path).write_text(json.dumps(data)+'\n')

    def mark_stack(self):
        initial=self.run_to('main')
        self.stack_start=self.symbols['__bss_end']-0x800000
        self.stack_top=initial['sp']
        for physical in range(self.stack_start,self.stack_top+1,64):
            count=min(64,self.stack_top+1-physical)
            pattern=[((physical+n)*37^165)&255 for n in range(count)]
            self.write_sram(physical,pattern)

    def stack_usage(self):
        # Wrap the physical 0x1000..0x10ff SRAM tail through the API alias.
        low=None
        for physical in range(self.stack_start,self.stack_top+1):
            value=self.read('SRAM',physical&4095,1)[0]
            if value!=((physical*37^165)&255):low=physical;break
        assert low is not None and low>self.stack_start,'Stack touched static SRAM'
        return dict(observed_stack_bytes=0x1100-low,untouched_gap_bytes=low-self.stack_start,
                    static_sram_bytes=self.stack_start-0x100)


@contextmanager
def launch(emulator,rom,elf,pages_mode=0):
    with tempfile.TemporaryDirectory(prefix='digdug-cuex-') as directory:
        directory=Path(directory)
        config=directory/'config.cfg'
        config.write_text(f'SpiRamPagesMode={pages_mode}\nResidentBootloader=0\n')
        with socket.socket() as reserve:
            reserve.bind(('127.0.0.1',0));port=reserve.getsockname()[1]
        with (directory/'emulator.log').open('w') as log:
            process=subprocess.Popen([str(Path(emulator).resolve()),'--headless','--paused','--unthrottled',
                '--api-port',str(port),'--config',str(config),'--data-dir',str(directory/'data'),
                '--resource-dir',str(Path(emulator).resolve().parent),str(Path(rom).resolve())],cwd=directory,
                env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},
                start_new_session=True,stdout=log,stderr=log)
            connection=None;session=None
            try:
                deadline=time.monotonic()+10
                while True:
                    try:connection=socket.create_connection(('127.0.0.1',port),timeout=1);break
                    except OSError:
                        if process.poll() is not None or time.monotonic()>deadline:
                            raise RuntimeError((directory/'emulator.log').read_text())
                        time.sleep(.05)
                session=Session(connection,elf)
                # Startup loading may have advanced toward the first video
                # field before a client connects. Reset to the explicit WAIT
                # boundary before poisoning SRAM or arming entry breakpoints.
                session.command('LOAD_ROM WAIT '+str(Path(rom).resolve()))
                yield session
            except Exception as error:
                log.flush()
                raise RuntimeError(f'{error}\nCUzeboxEx log:\n'+(directory/'emulator.log').read_text()[-4000:]) from error
            finally:
                # Ask the owned API process to quit normally before resorting
                # to signals; its separate session also isolates SDL teardown.
                if session is not None and process.poll() is None:
                    try:
                        connection.settimeout(2)
                        session.command('QUIT')
                    except (OSError,RuntimeError,ValueError):pass
                if process.poll() is None:
                    try:process.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        process.terminate()
                        try:process.wait(timeout=5)
                        except subprocess.TimeoutExpired:process.kill();process.wait()
                if session is not None:session.reader.close()
                if connection is not None:connection.close()
