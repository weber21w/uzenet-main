"""Extract the original object-dependent trap reaction actions."""
import json


def extract_item_interaction_data(rom):
    values=rom.prg[0x5ebe:0x5eca]
    assert values==bytes([15,13,14,15,15,15,22,20,21,22,22,22])
    metadata={'source_ranges':{'trap-actions.bin':{'start':0xdebe,'end_exclusive':0xdeca}},
              'slot_count':6,'trap_a0_source':0xdebe,'trap_90_source':0xdec4,
              'consumers':['$DE2B..$DEB6'],
              'runtime_storage':'Original PRG in the single UZE; typed files are build/analysis outputs only'}
    return {'item-interactions/trap-actions.bin':values,
            'item-interactions/metadata.json':(json.dumps(metadata,indent=2)+'\n').encode()},{'typed_bytes':12}
