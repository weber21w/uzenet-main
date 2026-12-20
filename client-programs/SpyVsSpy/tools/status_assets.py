"""Extract original held-object, overlay and exit-indicator sprite records."""
import json


def extract_status_data(rom):
    ranges={'held-positions.bin':(0xc965,0xc96f),'held-pointers.bin':(0xc96f,0xc979),
            'held-sprites.bin':(0xc979,0xc9ae),'overlay-sprites.bin':(0xef01,0xef23),
            'exit-sprites.bin':(0xfac7,0xfad8)}
    files={'status/'+name:rom.prg[a-0x8000:b-0x8000] for name,(a,b) in ranges.items()}
    pointers=[int.from_bytes(files['status/held-pointers.bin'][i:i+2],'little') for i in range(0,10,2)]
    assert pointers==[0xc979,0xc982,0xc98b,0xc994,0xc9a1]
    records=[]
    for address,end in zip(pointers+[0xef01,0xef12,0xfac7],pointers[1:]+[0xc9ae,0xef12,0xef23,0xfad8]):
        value=rom.prg[address-0x8000:end-0x8000]
        assert len(value)%4==1 and value[-1]==0x80
        assert all(value[i]!=0x80 for i in range(0,len(value)-1,4))
        records.append({'source':address,'end_exclusive':end,'sprites':(len(value)-1)//4})
    metadata={'source_ranges':{n:{'start':a,'end_exclusive':b} for n,(a,b) in ranges.items()},
              'held_pointers':pointers,'records':records,
              'consumers':['$C914..$C95A','$EF23..$EF65','$FA76..$FAC6'],
              'runtime_storage':'Original PRG in the single UZE; typed files are build/analysis outputs only'}
    files['status/metadata.json']=(json.dumps(metadata,indent=2)+'\n').encode()
    return files,{'typed_bytes':sum(b-a for a,b in ranges.values()),'sprite_records':len(records)}
