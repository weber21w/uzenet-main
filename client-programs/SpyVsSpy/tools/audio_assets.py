"""Original note periods, pointer lists and note/duration records."""
import json


def extract_audio_data(rom):
    def byte(a):return rom.prg[a-0x8000]
    def word(a):return byte(a)|(byte(a+1)<<8)
    lists={};patterns={};headers=[];covered=set()
    for index,p in enumerate([word(0xd248+2*i) for i in range(2)]+[word(0xd24c+2*i) for i in range(15)]):
        roots=[word(p+2*i) for i in range(4)] if index<2 else [word(p)]
        headers.append({'kind':'music' if index<2 else 'effect','command':index if index<2 else index-2,
                        'source':p,'lists':roots})
        for root in roots:
            assert 0xd2d8<=root<0xd3a0
            if root in lists:continue
            a=root;entries=[]
            while word(a)>>8:
                pat=word(a);assert 0xd3a0<=pat<0xd654
                entries.append(pat)
                if pat not in patterns:
                    end=pat;notes=[]
                    while byte(end):
                        assert end+1<0xd654
                        assert byte(end)&15<=12
                        notes.append({'note':byte(end),'duration':byte(end+1)})
                        end+=2
                    patterns[pat]={'source':pat,'end_exclusive':end+1,'notes':notes}
                    covered.update(range(pat,end+1))
                a+=2;assert a+1<0xd3a0
            lists[root]={'source':root,'end_exclusive':a+2,'patterns':entries,'terminator':word(a)}
            covered.update(range(root,a+2))
    gaps=[{'source':a,'byte':byte(a)} for a in range(0xd2d8,0xd654) if a not in covered]
    assert len(lists)==22 and len(patterns)==35 and len(covered)==883 and len(gaps)==9
    files={'audio/periods.bin':rom.prg[0x512b:0x5145],
           'audio/sequences.bin':rom.prg[0x52d8:0x5654]}
    metadata={'source_ranges':{'periods.bin':{'start':0xd12b,'end_exclusive':0xd145,'rom_file_offset':16+0x512b},
                               'sequences.bin':{'start':0xd2d8,'end_exclusive':0xd654,'rom_file_offset':16+0x52d8}},
        'headers':headers,'lists':list(lists.values()),'patterns':list(patterns.values()),'unreferenced_sequence_bytes':gaps,
        'pointer_termination':'High byte zero; low terminator byte is still copied to channel pattern pointer.',
        'note_termination':'A zero note resets pattern cursor and reloads duration one; next tick advances its list.',
        'pitch':'Native DEY/shift loop uses wrapped sum of upper note nibble and header octave; valid low nibble 0..12. Raw indices 13..15 alias six following source code bytes in cached PRG.',
        'conversion':'Unmodified original pointer/note/duration/period bytes; no synthesized replacement music.',
        'runtime_storage':'Original PRG inside the single padded UZE; typed files are intermediate build products.'}
    files['audio/metadata.json']=(json.dumps(metadata,indent=2)+'\n').encode()
    return files,{'typed_bytes':918,'pointer_lists':22,'patterns':35,'note_duration_records':sum(len(p['notes']) for p in patterns.values()),
                  'graph_referenced_bytes':883,'unreferenced_adjacent_bytes':9}
