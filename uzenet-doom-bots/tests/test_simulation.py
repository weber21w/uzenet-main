"""Native bot decisions must not mutate the confirmed world."""
import ctypes as C,json,time
from pathlib import Path
R=Path(__file__).resolve().parents[1];G=R.parent/'client-programs/DoomNew'
def main():
    results=[]
    for name in ('e1m1','map01','map07','map32','gdm03','dw501'):
        lib=C.CDLL(str(R/'build'/(name+'.so')))
        lib.doom_sim_init.argtypes=[C.c_char_p,C.c_uint16,C.c_uint8,C.c_uint8]
        assert lib.doom_sim_init(str(G/'default/MEGADOOM.UZE').encode(),23,15,3)
        size=lib.doom_sim_state(None,0);assert 0<size<=1536
        def state():
            data=C.create_string_buffer(size);assert lib.doom_sim_state(data,size)==size;return data.raw
        assert lib.doom_sim_init(str(G/'default/MEGADOOM.UZE').encode(),23,1,3)
        assert [state()[i*32+30] for i in range(4)]==[1,0,0,0]
        absent=state()[32:128]
        for _ in range(60):lib.doom_sim_step(bytes(12),1)
        assert state()[32:128]==absent,(name,'empty seats ran local bots')
        lib.doom_sim_step(bytes(12),3)
        assert [state()[i*32+30] for i in range(4)]==[1,1,0,0]
        before=state()[32:64]
        lib.doom_sim_step(bytes(12),3)
        assert state()[32:40]+state()[44:46]==before[:8]+before[12:14],(name,'admitted player moved without input')
        assert lib.doom_sim_init(str(G/'default/MEGADOOM.UZE').encode(),23,15,3)
        controls=set();start=time.process_time()
        for tick in range(1000):
            pads=bytearray(12);pads[0]=5 if tick%40<20 else 9;pads[1]=8 if tick%16>=8 else 0
            before=state()
            for seat in (1,2,3):
                sample=C.create_string_buffer(3);lib.doom_sim_bot(seat,sample)
                assert state()==before,(name,seat,'bot decision changed shared state')
                pads[seat*3:seat*3+3]=sample.raw;controls.add(sample.raw)
            lib.doom_sim_step(bytes(pads),15)
        seconds=time.process_time()-start
        assert len(controls)>1 and any(v[0] for v in controls),(name,controls)
        results.append(dict(map=name.upper(),steps=1000,private_brain_state=True,
                            input_patterns=len(controls),cpu_seconds_including_python_driver=seconds))
    (R/'build/simulation-result.json').write_text(json.dumps(dict(passed=True,maps=results),indent=2)+'\n')
    print(json.dumps(results))
if __name__=='__main__':main()
