#!/usr/bin/env python3
"""Replay continuous idle gameplay with original recorded clocks and NMI boundaries."""
import argparse,hashlib,json,subprocess,zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True);a=p.parse_args();out=a.build.resolve();out.mkdir(parents=True,exist_ok=True)
 s=(ROOT/'src/native/game.c').read_text()
 changes=[('    UpdateBenchCheer();periodicevents();updateplayers();','    nhl_replay_phase_enter();\n    UpdateBenchCheer();periodicevents();updateplayers();'),('    /* Preserve the original critical region for virtual interrupt scheduling. */\n    g.SoundLock[0]--;','    unsigned tick=nhl_replay_queue_before();\n    /* Preserve the original critical region for virtual interrupt scheduling. */\n    g.SoundLock[0]--;\n    nhl_replay_queue_locked(tick);'),('void hal_cost_mark(uint32_t a){}','void hal_cost_mark(uint32_t a){nhl_replay_cost(a);}'),('void forcefade(void) {','void forcefade(void) {nhl_replay_boundary(0);'),('void FadeIn(void) {','void FadeIn(void) {nhl_replay_boundary(1);'),('void MusicStart(uint32_t pointer){','void MusicStart(uint32_t pointer){nhl_replay_boundary(2);')]
 for old,new in changes:assert s.count(old)==1,old;s=s.replace(old,new,1)
 wrapper=out/'idle-timing-host.c';wrapper.write_text('void nhl_replay_phase_enter(void);\nunsigned nhl_replay_queue_before(void);\nvoid nhl_replay_queue_locked(unsigned);\nvoid nhl_replay_cost(unsigned);\nvoid nhl_replay_boundary(unsigned);\n#define main nhl_native_main\n'+s+'\nvoid nhl_replay_native_step(void){native_game_step(0);}\n')
 binary=out/'check_idle_timing';subprocess.run(['cc','-std=c11','-O1','-fwrapv','-I'+str(ROOT/'src/native'),str(ROOT/'tests/check_idle_timing.c'),str(wrapper),'-lm','-o',str(binary)],check=True)
 provenance=json.loads((ROOT/'tests/fixtures/idle-timing-reference.json').read_text());packed=(ROOT/'tests/fixtures/idle-timing.zlib').read_bytes();assert hashlib.sha256(packed).hexdigest()==provenance['fixture_sha256'];fixture=out/'idle-timing.bin';fixture.write_bytes(zlib.decompress(packed))
 r=subprocess.run([str(binary),str(ROOT/'assets/model-ro.bin'),str(fixture)],capture_output=True,text=True)
 if r.stderr:print(r.stderr)
 result=json.loads(r.stdout)if r.stdout else dict(passed=False,exit_code=r.returncode);result.update(recorded_cadence_supplied=True,runtime_schedule_prediction=False,scope=provenance['scope']);(out/'idle-timing-check.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2));assert r.returncode==0 and result['passed']
if __name__=='__main__':main()
