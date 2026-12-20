"""Extract original scripted controller records without replacing their bytes."""
import json


def extract_player_data(rom):
    def byte(a):return rom.prg[a-0x8000]
    def word(a):return byte(a)|(byte(a+1)<<8)
    assert bytes(byte(0x8eca+i) for i in range(7))==bytes([0,1,8,2,4,128,64])
    scripts=[]
    covered=set(range(0x8eca,0x8ee9))
    for index in range(12):
        address=word(0x8ed1+index*2);cursor=address;records=[]
        assert 0x8ee9<=address<0x8f37
        while byte(cursor)!=128:
            command,duration=byte(cursor),byte(cursor+1)
            assert command<7 and duration>0 and cursor+2<0x8f37
            records.append({'source':cursor,'command':command,'pad':byte(0x8eca+command),'duration':duration})
            covered.update((cursor,cursor+1));cursor+=2
        covered.add(cursor)
        scripts.append({'index':index,'source':address,'terminator':cursor,'records':records})
    # The original duplicates sentinel bytes between several sequences. They
    # remain part of the extracted range even though the consumer reads only
    # each command byte when deciding whether the next record terminates.
    padding=[a for a in range(0x8eca,0x8f37) if a not in covered]
    assert all(byte(a)==128 for a in padding)
    metadata={'source_start':0x8eca,'source_end_exclusive':0x8f37,
              'pad_table_source':0x8eca,'pointer_table_source':0x8ed1,
              'pad_values':[byte(0x8eca+i) for i in range(7)],
              'scripts':scripts,'duplicated_sentinel_addresses':padding,
              'consumer':'$8E38..$8EC9; eight-bit ASL indices and durations preserved',
              'runtime_storage':'Unchanged original PRG in the single UZE payload'}
    files={'players/script-data.bin':rom.prg[0xeca:0xf37],
           'players/metadata.json':(json.dumps(metadata,indent=2)+'\n').encode()}
    return files,{'scripts':12,'typed_bytes':0x8f37-0x8eca}
