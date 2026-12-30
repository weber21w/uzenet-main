"""Cross-check actual AVR decode/mix paths against the portable C reference.

Reuse the retained ring/reset/EOF/wrap fixture matrix. All three video modes
must advance the same three decoders and emit the same reference sample with
the same 240-cycle body. Sync edges remain mode-specific. No IRQ/SPI stubs
replace the actual mixer instructions; full-emulator GPIO is a separate gate.
"""
import argparse,ctypes,hashlib,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',required=True);a=p.parse_args();out=ROOT/a.build
    reference=ROOT/'tools/primalrage_scanline_audio_reference.c';library=out/'scanline-audio-reference.so'
    subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-O2','-shared','-fPIC',str(reference),'-o',str(library)],check=True)
    lib=ctypes.CDLL(str(library));byte=ctypes.c_uint8;pointer=ctypes.POINTER(byte)
    lib.primal_audio_reference_step.argtypes=[pointer]*8;lib.primal_audio_reference_step.restype=byte
    checker=ROOT/'tools/check_primalrage_finisher_mixer.py';source=checker.read_text();reports=[]
    for mode in (1,2,4):
        text=source.replace("O=R/'build/primalrage'",'O=Path('+repr(str(out))+')')
        assert text!=source
        text=text.replace('cpu.r[30]=2',f'cpu.r[30]={mode}')
        text=text.replace("rom_sha256=hashlib.sha256((O/'PRAGE.UZE').read_bytes()).hexdigest()","firmware_sha256=hashlib.sha256(rom).hexdigest()")
        text=text.replace("edges=={(127,)}",f'edges=={{{(60,)if mode==1 else(127,)if mode==2 else()!r}}}')
        old='       cpu.run(sym[\'update_sound\'],-1)';assert text.count(old)==1
        text=text.replace(old,'       cpu.reference_expected, cpu.reference_state, cpu.reference_accum = reference_step(cpu,sym,rom)\n'+old)
        old='   self.expected=max(0,min(255,128+sum((s*v>>8)-(v>>1) for s,v in zip(self.decoded,self.vols))))'
        assert text.count(old)==1
        text=text.replace(old,'''   self.expected=self.reference_expected
   for lane,(name,offset) in enumerate((('music',0),('sfx',0),('sfx',1))):
    assert self.mem[sym['spiram_adpcm_'+name+'_adpcm_state']+offset]==self.reference_state[lane]
    assert self.mem[sym['spiram_adpcm_'+name+'_accumulator']+offset]==self.reference_accum[lane]''')
        def reference_step(cpu,sym,rom):
            lanes=[('music',0),('sfx',0),('sfx',1)]
            state=(byte*3)(*[cpu.mem[sym['spiram_adpcm_'+n+'_adpcm_state']+k]for n,k in lanes])
            accum=(byte*3)(*[cpu.mem[sym['spiram_adpcm_'+n+'_accumulator']+k]for n,k in lanes])
            packed=(byte*3)(cpu.mem[62],cpu.mem[74],cpu.mem[sym['audio_sfx_packed1']])
            vols=(byte*3)(*cpu.vols)
            tables=[(byte*count).from_buffer_copy(rom[sym[name]:sym[name]+count])for name,count in [('audio_music_delta',256),('audio_music_next',256),('audio_aux_delta',360),('audio_aux_next',360)]]
            value=lib.primal_audio_reference_step(state,accum,packed,vols,*tables)
            return int(value),list(state),list(accum)
        namespace={'__file__':str(checker),'__name__':'__main__','reference_step':reference_step}
        exec(compile(text,str(checker),'exec'),namespace)
        row=dict(mode=mode,**namespace['report'])
        row['sync_edges_from_entry']=[list(v)for v in namespace['edges']]
        if mode!=2:row.pop('hsync_edge_from_entry')
        reports.append(row)
    result=dict(passed=True,cases=sum(r['cases']for r in reports),modes=reports,body_cycles=240,
                samples_per_field=253+18//2,sample_rate_hz=28636360/1820,all_90_aux_states=True,
                c_reference_sha256=sha(reference),firmware_sha256=sha(out/'PRAGE.bin'),checker_sha256=sha(Path(__file__)),
                hardware_tested=False,scope=__doc__)
    (out/'scanline-mixer-checks.json').write_text(json.dumps(result,indent=2)+'\n')
    print('PASS continuous scanline mixer:',result['cases'],'C/AVR paths across modes1/2/4',flush=True)
if __name__=='__main__':main()
