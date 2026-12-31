#!/usr/bin/env python3
"""Replay recorded original cadence/interrupts without restoring gameplay between updates."""
import argparse,json,subprocess,zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True);a=p.parse_args();out=a.build.resolve();out.mkdir(parents=True,exist_ok=True)
 source=(ROOT/'src/native/game.c').read_text()
 old='    UpdateBenchCheer();periodicevents();updateplayers();';assert source.count(old)==1
 source=source.replace(old,'    nhl_replay_phase_enter();\n'+old,1)
 old='    /* Preserve the original critical region for virtual interrupt scheduling. */\n    g.SoundLock[0]--;';assert source.count(old)==1
 source=source.replace(old,'    unsigned replay_tick=nhl_replay_queue_before();\n'+old+'\n    nhl_replay_queue_locked(replay_tick);',1)
 wrapper=out/'continuous-host.c';wrapper.write_text('void nhl_replay_phase_enter(void);\nunsigned nhl_replay_queue_before(void);\nvoid nhl_replay_queue_locked(unsigned);\n#define main nhl_native_main\n'+source+'\nvoid nhl_replay_native_step(void){native_game_step(0);}\n')
 binary=out/'check_continuous';subprocess.run(['cc','-std=c11','-O1','-fwrapv','-I'+str(ROOT/'src/native'),str(ROOT/'tests/check_continuous.c'),str(wrapper),'-lm','-o',str(binary)],check=True)
 fixture=out/'continuous-reference.bin';fixture.write_bytes(zlib.decompress((ROOT/'tests/fixtures/continuous-rules.zlib').read_bytes()))
 r=subprocess.run([str(binary),str(ROOT/'assets/model-ro.bin'),str(fixture)],capture_output=True,text=True)
 if r.stderr:print(r.stderr)
 result=json.loads(r.stdout) if r.stdout else dict(passed=False,exit_code=r.returncode)
 provenance=json.loads((ROOT/'tests/fixtures/continuous-rules.json').read_text());result.update(recorded_cadence_supplied=True,runtime_schedule_prediction=False,scope=provenance['scope'],historical_atomic_input_divergence=provenance['historical_atomic_input_divergence'],input_race_coverage=provenance['input_race_coverage'])
 (out/'continuous-check.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2));assert result['passed']
if __name__=='__main__':main()
