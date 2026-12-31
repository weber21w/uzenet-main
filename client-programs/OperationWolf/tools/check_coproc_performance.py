"""Enhanced local audio budgets with actual controller polling and combat.

Refills keep combat active through the measurement; these are assisted timing
fixtures, not unassisted campaign clears or physical hardware qualification.
"""
import hashlib,json
from check_performance import measure,OUT


def main():
    cases=[]
    for stage in range(6):
        for players in (1,3):
            cases.append(measure(players,stage=stage,combat=True,stress=True,
                                 fields=1800,coproc=True))
    for mice in (1,2,3):
        cases.append(measure(3,stage=3,combat=True,stress=True,fields=1800,
                             mouse_ports=mice,coproc=True))
    for ambush in (0,1):
        for players in (1,3):
            cases.append(measure(players,ambush=ambush,combat=True,stress=True,
                                 fields=1800,coproc=True))
    digest=hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest()
    assert all(c['uze_sha256']==digest for c in cases)
    report={'status':'passed'if all(c['window']['constant_30_met']for c in cases)else'failed',
            'uze_sha256':digest,'windows':[c['window']for c in cases],
            'hardware_tested':False,'resource_refill_fixture':True,
            'scope':__doc__.strip(),
            'observed_untouched_stack_margin_bytes':min(c['observed_untouched_stack_margin_bytes']for c in cases),
            'raster_misses':sum(c['raster_misses']for c in cases),
            'lost_input_fields':sum(c['lost_input_fields']for c in cases)}
    (OUT/'coproc-performance.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
    assert report['status']=='passed',report


if __name__=='__main__':main()
