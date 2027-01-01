"""Two same-field air attacks preserve separate available voice channels."""
import struct
from native_fixture import Scene
from source_quick_audio import ROSTER,voice_base


def exercise(api,symbols,reset):
    s=Scene(api,symbols);cases=[]
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(a=0,b=0):run('mk_input_ready');s.store('mk_input_raw',struct.pack('<HH',a,b));run('mk_simulated')
    def count():return int.from_bytes(s.raw('audio_effects',2),'little')
    def quiet():
        s.store('spiram_adpcm_sfx_active',[0,0]);s.store('spiram_adpcm_sfx_volume',[0,0]);s.store('sfx_left',bytes(4));s.store('queued_name',[255]);s.store('audio_sfx_request',[255])
    for f in ROSTER:
        for first in (0,1):
            reset(f);base=s.camera()>>16;s.place_roots([(base+70)<<16,(base+240)<<16]);s.face_players();s.store('mk_no_repell',[255]);s.store('mk_dispatch_first',[first]);quiet()
            field(16,16);assert s.raw('mk_native_jump',2)==bytes([1,1]),(f,first,'both jumps not accepted')
            field();field();quiet();before=count();field(2,512)
            assert s.raw('mk_action',2)==bytes([8,9]),(f,first,'both air attacks not accepted')
            voice=voice_base(f,0)
            assert (count()-before)&65535==(0 if voice==255 else 2),(f,first,'simultaneous air voice was lost')
            if voice!=255:assert all(s.raw('spiram_adpcm_sfx_active',2)) and all(v in (voice,voice+1) for v in s.raw('audio_sfx_current',2)),(f,first,'wrong source voice group')
            before=count();field(2,512);field(2,512);assert count()==before,'held simultaneous air buttons retriggered'
            cases.append(dict(fighter=f,dispatch_first=first,voice_base=voice,test='simultaneous upright punch/kick and held-input silence'))
    return dict(passed=True,cases=cases,scope='All8 fighters, both actual process orders, two accepted ordinary air strikes in one field, separate free voice lanes and held-input silence; native robot silence retained.')
