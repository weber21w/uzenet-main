"""Interactive host plumbing around the existing pinned primary APU reference."""
from pathlib import Path
import struct
import subprocess
from prepare_apu_reference import prepare
from rom import ROOT


def compile_reference(directory):
    primary=prepare();target=Path(directory)/'reference-live'
    subprocess.run(['g++','-std=c++17','-O2','-I',str(ROOT/'tests/apu_reference'),'-I',str(primary),str(ROOT/'tests/apu_bus_live.cpp'),'-o',str(target)],check=True)
    return target


class Primary:
    def __init__(self,executable):self.executable=executable
    def __enter__(self):
        self.process=subprocess.Popen([str(self.executable)],stdin=subprocess.PIPE,stdout=subprocess.PIPE)
        self.time=0;self.events=[];self.output=self.command(0);return self
    def command(self,kind,address=0,value=0,cycles=0):
        p=struct.pack('<BHBH',kind,address,value,cycles);self.events.append(p)
        self.process.stdin.write(p);self.process.stdin.flush()
        result=self.process.stdout.read(52)
        assert len(result)==52,('Primary reference terminated',self.process.poll())
        self.output=result;return result
    def reset(self):self.time=0;return self.command(0)
    def sync(self,time):
        delta=(time-self.time)&0xffffffff;assert delta<=65535,(self.time,time)
        result=self.command(3,cycles=delta);self.time=time;return result
    def state(self):return self.output[4:]+struct.pack('<I',self.time)
    def __exit__(self,*exc):
        self.process.stdin.close()
        if exc[0]:self.process.terminate()
        assert self.process.wait(timeout=5)==0 or exc[0]
        self.process.stdout.close()
