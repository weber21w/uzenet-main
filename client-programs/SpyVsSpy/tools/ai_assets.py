"""Extract original AI directions, target records, delays and dispatch metadata."""
import json


def extract_ai_data(rom):
    ranges={'rotate.bin':(0xf356,0xf35a),'reverse.bin':(0xf364,0xf368),
        'exit-order.bin':(0xf3b1,0xf3c1),'exit-targets.bin':(0xf3c1,0xf3cd),
        'exit-objects.bin':(0xf3cd,0xf3d1),'object-targets.bin':(0xf4a6,0xf4ce),
        'object-requests.bin':(0xf7a7,0xf7b1),'patience.bin':(0xf7dc,0xf7e4),
        'avoid-directions.bin':(0xf88c,0xf894),'avoid-targets.bin':(0xf894,0xf8a4)}
    files={f'ai/{name}':rom.prg[a-0x8000:b-0x8000] for name,(a,b) in ranges.items()}
    assert sorted(files['ai/rotate.bin'])==list(range(4)) and sorted(files['ai/reverse.bin'])==list(range(4))
    assert all(sorted(files['ai/exit-order.bin'][i:i+4])==list(range(4)) for i in range(0,16,4))
    assert files['ai/exit-objects.bin']==bytes([10,12,11,13])
    dispatch={}
    for name,a,n in (('separate',0xf27b,14),('shared',0xf2c6,10)):
        values=[int.from_bytes(rom.prg[a-0x8000+i*2:a-0x8000+i*2+2],'little') for i in range(n)]
        assert all(0xf4ce<=p<0xf9de for p in values)
        dispatch[name]={'source':a,'count':n,'targets':values}
    metadata={'source_ranges':{name:{'start':a,'end_exclusive':b,'rom_file_offset':16+a-0x8000} for name,(a,b) in ranges.items()},
        'dispatch':dispatch,'record_fields':{'exit-targets.bin':['x','y','object'],
            'object-targets.bin':['x','y','object','axis'],'avoid-targets.bin':['x','y','object','axis']},
        'conversion':'Original byte values and eight-bit arithmetic; no redrawn/replacement data.',
        'runtime_storage':'Original PRG cached from the single padded UZE; typed files are build/analysis products.'}
    files['ai/metadata.json']=(json.dumps(metadata,indent=2)+'\n').encode()
    return files,{'typed_bytes':sum(b-a for a,b in ranges.values()),'dispatch_entries':24}
