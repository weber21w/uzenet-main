#!/usr/bin/env python3
"""Check full-precision original weather outcomes and frozen event thresholds."""
import ctypes as C,json,subprocess,tempfile
from pathlib import Path
from party_wire import Party,sample_party
from applesoft_float import encode
ROOT=Path(__file__).resolve().parents[1]
def main():
 source=json.loads((ROOT/'tests/fixtures/weather_event_original.json').read_text())
 with tempfile.TemporaryDirectory() as d:
  so=Path(d)/'weather.so';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC',*[str(ROOT/n) for n in ('daily_sim.c','oregon_float.c','oregon_random.c','journey_events.c','grave_game.c')],'-o',str(so)],check=True)
  lib=C.CDLL(str(so));ptr=C.POINTER(Party);random=C.CFUNCTYPE(C.c_uint16,ptr);live=random(('OregonPartyRandom16',lib))
  lib.OregonDailyChooseWeather.argtypes=[ptr,random];lib.OregonJourneyProbabilities.argtypes=[ptr,C.POINTER(C.c_uint8*5)]
  for case in source['cases']:
   p=sample_party();p.landmark=case['landmark'];p.next_landmark=p.landmark+1;p.month=case['month'];p.leg_month=case['leg_month'];p.items[6]=case['food'];p.simulation_flags=2
   p.weather_ready=1;p.weather=case['weather'];p.temperature=case['temperature'];p.precip=case['precip']
   for i,key in enumerate(('health','water','snow')):p.simulation[i][:]=bytes.fromhex(case[key])
   p.simulation[5][:]=encode(100);p.random_ready=1;p.random_state[:]=bytes.fromhex(case['seed']);thresholds=((C.c_uint8*5)*15)()
   lib.OregonJourneyProbabilities(C.byref(p),thresholds)
   assert [bytes(n).hex() for n in thresholds]==case['thresholds'],(case,'RE table',[bytes(n).hex() for n in thresholds])
   lib.OregonDailyChooseWeather(C.byref(p),live)
   assert [p.weather,p.temperature,p.precip]==case['after'],(case,'weather',[p.weather,p.temperature,p.precip])
   assert bytes(p.random_state).hex()==case['rng_after'],(case,'RNG')
 report={'status':'PASS','original_rom_boundary_entries':len(source['cases']),'event_probability_values':15*len(source['cases']),'weather_and_full_rng_states':len(source['cases']),'scope':source['scope']}
 (ROOT/'tests/results/weather_event_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
