#!/usr/bin/env python3
"""Replay original gameplay with recorded timing boundaries; defaults to the 1,747-update Period 2 fixture."""
import argparse,hashlib,json,os,subprocess,zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--build',type=Path,required=True)
 p.add_argument('--fixture',type=Path,default=ROOT/'tests/fixtures/period2-timing.zlib')
 p.add_argument('--provenance',type=Path,default=ROOT/'tests/fixtures/period2-timing-reference.json')
 p.add_argument('--source',type=Path,help='Optional historical source for a negative control')
 p.add_argument('--sanitize',action='store_true')
 a=p.parse_args();out=a.build.resolve();out.mkdir(parents=True,exist_ok=True)
 source=a.source if a.source else ROOT/'src/native/game.c'
 s=source.read_text()
 changes=[('    UpdateBenchCheer();periodicevents();updateplayers();','    nhl_replay_phase_enter();\n    UpdateBenchCheer();periodicevents();updateplayers();'),('    /* Preserve the original critical region for virtual interrupt scheduling. */\n    g.SoundLock[0]--;','    unsigned tick=nhl_replay_queue_before(a);\n    /* Preserve the original critical region for virtual interrupt scheduling. */\n    g.SoundLock[0]--;\n    nhl_replay_queue_locked(tick);'),('void hal_cost_mark(uint32_t a){}','void hal_cost_mark(uint32_t a){nhl_replay_cost(a);}'),('void StreamSfx(uint16_t a){','void StreamSfx(uint16_t a){nhl_replay_boundary(0x300+a);'),('void forcefade(void) {','void forcefade(void) {nhl_replay_boundary(0);'),('void FadeIn(void) {','void FadeIn(void) {nhl_replay_boundary(1);'),('void MusicStart(uint32_t pointer){','void MusicStart(uint32_t pointer){nhl_replay_boundary(2);')]
 changes.extend([
 ('  SoundUpdate();UpdateStreamSfx();\n }', '  nhl_replay_nmi_enter();SoundUpdate();UpdateStreamSfx();nhl_replay_nmi_exit();nhl_replay_field_end();\n }'),
 ('        g.paddir[i] = rom8(', '        nhl_replay_input(i);\n        g.paddir[i] = rom8('),
 ('        g.padchange[i] = g.PadRaw1[i] ^ g.padlast1[i];', '        nhl_replay_input(5+2*i);\n        g.padchange[i] = g.PadRaw1[i] ^ g.padlast1[i];'),
 ('        g.padnew1[i] = g.padchange[i] & g.PadRaw1[i];', '        nhl_replay_input(6+2*i);\n        g.padnew1[i] = g.padchange[i] & g.PadRaw1[i];'),
 ('        g.padlast1[i] = g.PadRaw1[i];', '        nhl_replay_input(15+i);\n        g.padlast1[i] = g.PadRaw1[i];')])
 for old,new in changes:assert s.count(old)==1,old;s=s.replace(old,new,1)
 wrapper=out/'period2-timing-host.c';wrapper.write_text('void nhl_replay_nmi_enter(void);\nvoid nhl_replay_nmi_exit(void);\nvoid nhl_replay_field_end(void);\nvoid nhl_replay_input(unsigned);\nvoid nhl_replay_phase_enter(void);\nunsigned nhl_replay_queue_before(unsigned);\nvoid nhl_replay_queue_locked(unsigned);\nvoid nhl_replay_cost(unsigned);\nvoid nhl_replay_boundary(unsigned);\n#define main nhl_native_main\n'+s+'\nvoid nhl_replay_native_step(void){native_game_step(0);}\n')
 flags=['-fsanitize=address,undefined','-fno-omit-frame-pointer','-fno-pie','-no-pie']if a.sanitize else[]
 binary=out/'check_period2_timing';subprocess.run(['cc','-std=c11','-O1','-g','-fwrapv',*flags,'-I'+str(ROOT/'src/native'),str(ROOT/'tests/check_stream_timing.c'),str(wrapper),'-lm','-o',str(binary)],check=True)
 provenance=json.loads(a.provenance.read_text());packed=a.fixture.read_bytes();assert hashlib.sha256(packed).hexdigest()==provenance['fixture_sha256'];fixture=out/'period2-timing.bin';fixture.write_bytes(zlib.decompress(packed))
 env={**os.environ,'ASAN_OPTIONS':'detect_leaks=0:halt_on_error=1','UBSAN_OPTIONS':'halt_on_error=1'}if a.sanitize else None
 r=subprocess.run([str(binary),str(ROOT/'assets/model-ro.bin'),str(fixture)],capture_output=True,text=True,env=env)
 if r.stderr:print(r.stderr)
 result=json.loads(r.stdout)if r.stdout else dict(passed=False,exit_code=r.returncode);result.update(recorded_cadence_supplied=True,runtime_schedule_prediction=False,sanitized=a.sanitize,source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),fixture_sha256=provenance['fixture_sha256'],scope=provenance['scope']);(out/'period2-timing-check.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2));assert r.returncode==0 and result['passed']
if __name__=='__main__':main()
