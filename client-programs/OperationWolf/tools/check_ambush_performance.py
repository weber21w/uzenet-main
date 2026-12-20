"""Measure both surprise-attack variants, including P2-only mouse polling."""
import hashlib,json
from check_performance import measure,OUT

def main():
    cases=[measure(players,fields=1800,combat=True,stress=True,ambush=variant)
           for variant in (0,1)for players in (1,3)]
    cases.append(measure(3,fields=1800,combat=True,stress=True,ambush=1,mouse_ports=2))
    report={'status':'passed'if all(c['window']['constant_30_met']for c in cases)else 'failed',
            'uze_sha256':hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest(),
            'windows':[c['window']for c in cases],
            'raster_misses':sum(c['raster_misses']for c in cases),'lost_input_fields':sum(c['lost_input_fields']for c in cases),
            'scope':'Actual AVR surprise-attack combat with physical controller polling; original scripts/quotas, explicit health/ammo refills; not hardware qualification',
            'hardware_tested':False}
    assert all(w['active_combat_fields']==1800 for w in report['windows'])
    (OUT/'ambush-performance.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
    assert report['status']=='passed'
if __name__=='__main__':main()
