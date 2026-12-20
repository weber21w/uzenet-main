"""Extract original action chains, scripts, records and direct-audio commands."""
import json


def extract_action_data(rom):
    def byte(a):return rom.prg[a-0x8000]
    def word(a):return byte(a)|byte(a+1)<<8
    chains=[];scripts=[];records=[]
    for action in range(1,28):
        start=word(0x9c07+(action-1)*2);p=start;values=[]
        assert 0x9c3d<=start<0x9cf4
        while byte(p)!=255:
            assert 1<=byte(p)<=27
            values.append(byte(p));p+=1;assert p<0x9cf4
        chains.append({'action':action,'source':start,'end_exclusive':p+1,'actions':values})
    for actor,base in ((0,0x9d0f),(32,0x9d45)):
        for action in range(1,28):
            start=word(base+(action-1)*2);p=start;values=[]
            assert 0x9d7b<=start<0x9f0b
            while byte(p)!=255:
                token=byte(p);assert token%2==0 and token<152
                values.append(token);p+=1;assert p<0x9f0b
            scripts.append({'actor':actor,'action':action,'source':start,'end_exclusive':p+1,'tokens':values})
    for actor,base,start in ((0,0x9f0b,0xa03b),(32,0x9fa3,0xa1b7)):
        for index in range(76):
            pointer=word(base+2*index);assert pointer==start+index*5
            records.append({'actor':actor,'index':index,'source':pointer,
                            'bytes':[byte(pointer+i) for i in range(5)]})
    for entries,start,end in ((chains,0x9c3d,0x9cf4),(scripts,0x9d7b,0x9f0b)):
        unique=sorted({(r['source'],r['end_exclusive']) for r in entries})
        assert unique[0][0]==start and unique[-1][1]==end
        assert all(a[1]==b[0] for a,b in zip(unique,unique[1:]))
    dispatch=[word(0xd1b1+i*2) for i in range(8)]
    assert dispatch==[0xd210,0xd21b,0xd1c1,0xd1e5,0xd21b,0xd21b,0xd21b,0xd21b]
    ranges={'chain-pointers.bin':(0x9c07,0x9c3d),'chains.bin':(0x9c3d,0x9cf4),
            'sound-selectors.bin':(0x9cf4,0x9d0f),'script-pointers.bin':(0x9d0f,0x9d7b),
            'scripts.bin':(0x9d7b,0x9f0b),'record-pointers.bin':(0x9f0b,0xa03b),
            'records.bin':(0xa03b,0xa333),'direct-audio.bin':(0xd234,0xd248)}
    files={'actions/'+n:rom.prg[a-0x8000:b-0x8000] for n,(a,b) in ranges.items()}
    metadata={'source_ranges':{n:{'start':a,'end_exclusive':b} for n,(a,b) in ranges.items()},
              'chains':chains,'scripts':scripts,'records':records,'direct_audio_dispatch':dispatch,
              'record_fields':['frame','dx_byte','dy_byte','duration','repeat'],
              'runtime_storage':'Original PRG in the single UZE; typed files are build/analysis outputs only'}
    files['actions/metadata.json']=(json.dumps(metadata,indent=2)+'\n').encode()
    return files,{'typed_bytes':sum(b-a for a,b in ranges.values()),'actions':27,'actor_scripts':54,'records':152}
