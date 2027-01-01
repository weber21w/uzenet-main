"""Host binding for the portable C audio reference, used by AVR cross-checks."""
import ctypes,hashlib,subprocess,tempfile
from pathlib import Path

SOURCE=Path(__file__).resolve().parent/'reference/audio_mixer.c'
class Lane(ctypes.Structure):
    _fields_=[(n,ctypes.c_uint8) for n in ('accumulator','state','packed','active','volume','pending_volume','head','tail','eof','underrun')]+[('ring',ctypes.c_uint8*192)]
class State(ctypes.Structure):
    _fields_=[('lane',Lane*3)]+[(n,ctypes.c_uint8) for n in ('phase','reset_pending','reset_at','boundary_pending')]

class Reference:
    def __init__(self,rom,symbols):
        self.tmp=tempfile.TemporaryDirectory(prefix='umk3-audio-reference-')
        library=Path(self.tmp.name)/'audio.so'
        subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC',str(SOURCE),'-o',str(library)],check=True,capture_output=True)
        self.lib=ctypes.CDLL(str(library));self.lib.umk3_audio_reference_size.restype=ctypes.c_size_t
        assert self.lib.umk3_audio_reference_size()==ctypes.sizeof(State)
        self.step=self.lib.umk3_audio_reference_line
        self.step.argtypes=[ctypes.POINTER(State),ctypes.POINTER(ctypes.c_uint8),ctypes.POINTER(ctypes.c_uint8),ctypes.c_uint8,ctypes.POINTER(ctypes.c_uint8)];self.step.restype=ctypes.c_uint8
        self.tables=[]
        for name,size in (('music',512),('aux',1024)):
            address=symbols['audio_'+name+'_delta'];self.tables.append((ctypes.c_uint8*size).from_buffer_copy(rom[address:address+size]))
        self.source_sha256=hashlib.sha256(SOURCE.read_bytes()).hexdigest()

    def prepare(self,cpu,symbols,mode):
        state=State()
        for i,(name,slot,size) in enumerate((('music',0,192),('sfx',0,96),('sfx',1,96))):
            lane=state.lane[i]
            for field,suffix in (('accumulator','accumulator'),('state','adpcm_state'),('active','active'),('volume','volume')):
                setattr(lane,field,cpu.mem[symbols['spiram_adpcm_'+name+'_'+suffix]+slot])
            for field in ('head','tail','eof','underrun'):setattr(lane,field,cpu.mem[symbols['audio_'+name+'_'+('underruns' if field=='underrun' else field)]+slot])
            lane.packed=cpu.mem[62 if i==0 else 74 if i==1 else symbols['audio_sfx_packed1']]
            if i:lane.pending_volume=cpu.mem[symbols['spiram_adpcm_sfx_pending_volume']+slot]
            base=symbols['audio_'+name+'_ring']+slot*size
            lane.ring[:size]=cpu.mem[base:base+size]
        state.phase=cpu.mem[32+0x2b]
        for n in ('reset_pending','reset_at','boundary_pending'):setattr(state,n,cpu.mem[symbols['spiram_adpcm_music_boundary_pending' if n=='boundary_pending' else 'audio_music_'+n]])
        decoded=(ctypes.c_uint8*3)();sample=self.step(ctypes.byref(state),*self.tables,mode,decoded)
        return state,list(decoded),sample

    def compare(self,state,cpu,symbols):
        assert cpu.mem[32+0x2b]==state.phase
        for n in ('reset_pending','reset_at','boundary_pending'):assert cpu.mem[symbols['spiram_adpcm_music_boundary_pending' if n=='boundary_pending' else 'audio_music_'+n]]==getattr(state,n),n
        for i,(name,slot) in enumerate((('music',0),('sfx',0),('sfx',1))):
            lane=state.lane[i]
            for field,suffix in (('accumulator','accumulator'),('state','adpcm_state'),('active','active'),('volume','volume')):
                assert cpu.mem[symbols['spiram_adpcm_'+name+'_'+suffix]+slot]==getattr(lane,field),(i,field)
            for field in ('head','tail','eof','underrun'):assert cpu.mem[symbols['audio_'+name+'_'+('underruns' if field=='underrun' else field)]+slot]==getattr(lane,field),(i,field)
            assert cpu.mem[62 if i==0 else 74 if i==1 else symbols['audio_sfx_packed1']]==lane.packed
