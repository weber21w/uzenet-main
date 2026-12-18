"""Extract the source death penalty and respawn-deadline intervals."""
import json


def extract_respawn_data(rom):
    values=rom.prg[0x6117:0x6119]
    assert values==bytes([30,10])
    metadata={'source_ranges':{'intervals.bin':{'start':0xe117,'end_exclusive':0xe119}},
              'penalty_steps':30,'respawn_deadline_steps':10,
              'consumers':['$E19B..$E24A'],
              'runtime_storage':'Original PRG in the single UZE; typed files are build/analysis outputs only'}
    return {'respawn/intervals.bin':values,'respawn/metadata.json':(json.dumps(metadata,indent=2)+'\n').encode()},{'typed_bytes':2}
