"""Host transport for unchanged primary channel/frame code, without wave timers."""
from pathlib import Path
import struct
import subprocess
from apu_live import Primary
from check_apu_control import prepare as prepare_control
from rom import ROOT


def compile_reference(directory):
    directory=Path(directory);prepare_control(directory)
    target=directory/'reference-live'
    subprocess.run(['g++','-std=c++17','-O2','-I',str(ROOT/'tests/apu_control_reference'),
        '-I',str(ROOT/'data/reference-apu-control/sources'),'-I',str(ROOT/'data/reference-apu/sources'),
        '-I',str(directory/'include'),'-I',str(ROOT/'tests/apu_reference'),
        str(ROOT/'tests/apu_control_reference/tone_bus.cpp'),'-o',str(target)],check=True)
    return target


class TonePrimary(Primary):
    def command(self,kind,address=0,value=0,cycles=0):
        packet=struct.pack('<BHBH',kind,address,value,cycles);self.events.append(packet)
        self.process.stdin.write(packet);self.process.stdin.flush()
        result=self.process.stdout.read(73)
        assert len(result)==73,('Primary tone reference terminated',self.process.poll())
        self.output=result;return result
    def state(self):
        # Timestamp stays at bytes 48..51, before the added control state.
        return self.output[4:52]+struct.pack('<I',self.time)+self.output[52:]
