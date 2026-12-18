"""Extract the original bare/weapon combat damage values."""
import json


def extract_combat_data(rom):
    values=rom.prg[0x2603:0x2606]
    assert values==bytes([2,4,6])
    metadata={'source_ranges':{'damage.bin':{'start':0xa603,'end_exclusive':0xa606}},
              'bare':2,'weapon14':4,'other_nonzero_weapons':6,
              'consumers':['$A7E0..$A802'],
              'runtime_storage':'Original PRG in the single UZE; typed files are build/analysis outputs only'}
    return {'combat/damage.bin':values,'combat/metadata.json':(json.dumps(metadata,indent=2)+'\n').encode()},{'typed_bytes':3}
