#!/usr/bin/env python3
"""Compare measured resident-RAM work paths with the verified banked baseline.

Cycles were measured at native function entry/return during each oracle case.
Test work/device/video callbacks remain included. This is not a raster/audio/
network or worst-case deadline result. Outer snapshot loads/commits are excluded.
"""
from hashlib import sha256
import json
from pathlib import Path
from rom import ROOT,write_if_changed


def main():
    directory=ROOT/'data/tests';resident=directory/'resident-mainloop/report.json';baseline=directory/'mainloop-benchmark.json'
    r=json.loads(resident.read_text());b=json.loads(baseline.read_text());assert r['passed'] and b['passed']
    for p,h in r['sources'].items():assert sha256((ROOT/p).read_bytes()).hexdigest()==h,p
    assert sha256((directory/'resident-mainloop/resident-mainloop.elf').read_bytes()).hexdigest()==r['fixture_elf_sha256']
    for family,h in b['oracle_report_sha256'].items():
        p=directory/family/'report.json';assert sha256(p.read_bytes()).hexdigest()==h,family
        for source,digest in json.loads(p.read_text())['sources'].items():assert sha256((ROOT/source).read_bytes()).hexdigest()==digest,source
    assert sha256((ROOT/'tools/bench_mainloop.py').read_bytes()).hexdigest()==b['checker_sha256']
    by_name={row['name']:row for row in r['results']};results=[]
    for old in b['results']:
        new=by_name[old['fixture']]
        for k in ('function','video_callbacks','pad_samples','source_io_events','apu_status_input','work_cycles','work_instruction_callbacks','work_digest','fade_short','fade_long','fade_source_cycles'):
            other={'video_callbacks':'video_waits','source_io_events':'source_io_events','apu_status_input':'apu_status_input'}.get(k,k)
            assert old[k]==new[other],(old['fixture'],k)
        result=dict(name=old['fixture'],function=new['function'],banked_native_avr_cycles=old['native_avr_cycles'],resident_native_avr_cycles=new['native_avr_cycles'],saved_avr_cycles=old['native_avr_cycles']-new['native_avr_cycles'])
        results.append(result);print(result['name'],result['banked_native_avr_cycles'],'->',result['resident_native_avr_cycles'],'AVR clocks',flush=True)
    report=dict(passed=True,scope=__doc__,rom_sha256=r['rom_sha256'],resident_report_sha256=sha256(resident.read_bytes()).hexdigest(),banked_benchmark_sha256=sha256(baseline.read_bytes()).hexdigest(),checker_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),results=results)
    write_if_changed(directory/'resident-mainloop-benchmark.json',json.dumps(report,indent=2)+'\n')

if __name__=='__main__':main()
