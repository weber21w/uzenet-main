"""Extract source door/stair display selectors and lock-reaction commands."""
import json


def extract_mechanism_data(rom):
    ranges={'door-selectors.bin':(0x8bd8,0x8be2),'stair-views.bin':(0xbe15,0xbe1b),
            'lock-reaction-actions.bin':(0xe0c4,0xe0c8)}
    expected={'door-selectors.bin':bytes([10,12,11,13,0,1,0,1,1,0]),
              'stair-views.bin':bytes([0,1,0,1,1,0]),'lock-reaction-actions.bin':bytes([16,18,17,19])}
    files={}
    for name,(start,end) in ranges.items():
        value=rom.prg[start-0x8000:end-0x8000];assert value==expected[name],name
        files['mechanisms/'+name]=value
    metadata={'source_ranges':{n:{'start':s,'end_exclusive':e} for n,(s,e) in ranges.items()},
              'door_state_base':0x057f,'door_index_source':0x059f,'door_slot_masks_source':0x8d6a,
              'door_slot_masks':[1,4,16,64],'stair_state_base':0x05a0,
              'consumers':['$8BE2..$8D3C','$BE1B..$C012','$E0C8..$E116','$EF66..$EFD3'],
              'runtime_storage':'Original PRG in the single UZE; typed files are build/analysis outputs only'}
    files['mechanisms/metadata.json']=(json.dumps(metadata,indent=2)+'\n').encode()
    return files,{'typed_bytes':sum(e-s for s,e in ranges.values()),'door_directions':4,'view_modes':3}
