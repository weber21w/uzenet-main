"""Check linked damage arithmetic against retained original CC contacts.

This checks normalized impact records and resident scaling data. It does not
substitute for controller/contact tests of record selection and victim state.
"""
import argparse,hashlib,json
from pathlib import Path
from mechanics_avr_model import MechanicsAVR
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--build',type=Path,required=True);folder=p.parse_args().build.resolve()
d=MechanicsAVR(folder);raw=(R/'assets/custom-combo-impacts.json').read_bytes();source=json.loads(raw)
tables={k:bytes.fromhex(v['hex'])for k,v in source['tables'].items()}
entry=d.meta['fighter_tables']['special_combo_defense'];address=d.table+entry['offset']
assert entry['bytes']==352 and d.spi[address:address+352]==tables['combo']
cases=custom_cases=0
for index,v in enumerate(source['damage_vectors']):
    custom,ahp,hp,identity,level,combo,victim_custom,record,owner_level,r1,r2,guard,expected=v
    assert tables['defense'][identity*32+level]==0,'Identity defense requires separate runtime integration'
    b=bytes.fromhex(record)
    bank=(7 if b[24] else 5+bool(b[4]&64) if b[4]&128 else 8+2*bool(b[19])) if victim_custom else (b[4]>>7)+((b[4]>>5)&2)
    impact=bytes([tables['base'][((b[22]if custom else b[4])&31)*32+owner_level],b[10],b[11],b[13]&31,b[5]&15,b[9],b[14]&127,b[8],b[15],bank,int(bool(b[16])),b[20],(b[6]&63)|(64 if b[4]&128 or b[9]in(4,7,28)else 0)|(b[14]&128)])
    d.fresh();d.mem[0x3200:0x320d]=impact;d.r[14]=r2;d.r[12]=guard
    got=d.call('SpecialDamageFrom',0x3200,ahp,hp,combo,r1)&255
    assert got==expected,(index,v,impact.hex(),got,expected)
    cases+=1;custom_cases+=bool(custom)
report=dict(passed=True,cases=cases,custom_contacts=custom_cases,original_scaling_bytes=352,
    normalized_impact_arithmetic=True,record_selection_controller_tests_required=True,
    only_raw_SPI_substituted=True,hardware_tested=False,
    resource_sha256=hashlib.sha256(raw).hexdigest(),code_sha256=hashlib.sha256((folder/'SFA2-walk.bin').read_bytes()).hexdigest())
(folder/'custom-damage-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
