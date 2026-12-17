"""Measure physical-pad combat on each mission, solo and co-op."""
import hashlib,json
from check_performance import measure,OUT

def main():
    cases=[];digest=hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest()
    for stage in range(6):
        for players in (1,3):
            path=OUT/'performance'/str(stage)/'combat'/str(players)/'measurement.json'
            cached=json.loads(path.read_text()) if path.exists() else {}
            cases.append(cached if cached.get('uze_sha256')==digest and cached.get('measurement_schema')==2 else measure(players,stage=stage,combat=True))
    assert len({c['uze_sha256'] for c in cases})==1
    report={'status':'measured','target_met':all(c['window']['constant_30_met'] for c in cases),'target_pictures_per_second':30,
        'uze_sha256':cases[0]['uze_sha256'],'windows':[c['window'] for c in cases],
        'raster_misses':sum(c['raster_misses'] for c in cases),'lost_input_fields':sum(c['lost_input_fields'] for c in cases),
        'sd_access_during_combat':any(c['sd_access_during_combat'] for c in cases),
        'observed_untouched_stack_margin_bytes':min(c['observed_untouched_stack_margin_bytes'] for c in cases),'hardware_tested':False,
        'scope':'Fresh mission entries, source ticks 300 (+/-2)..900 (+/-2); firing, grenades and moving aim through physical pad polling; not an exhaustive late-phase worst-case budget'}
    (OUT/'campaign-performance.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
