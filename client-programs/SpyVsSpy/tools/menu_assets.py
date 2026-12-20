"""Original option/help text, selector tables and audio-control header records."""
import json


def extract_menu_data(rom):
    def byte(a): return rom.prg[a-0x8000]
    def word(a): return byte(a)|byte(a+1)<<8
    text=[]
    for directory,end in ((0xe626,0xe663),(0xfd6e,0xfdc0)):
        starts=[]
        for i in range(5):
            pointer=word(directory+10+i*2)
            start=pointer
            while byte(pointer)!=128:
                pointer+=1
                assert pointer<end,'Unterminated menu text'
            text.append({'directory':directory,'index':i,'x':byte(directory+i),'y':byte(directory+5+i),
                         'source':start,'end_exclusive':pointer+1})
            starts.append(start)
        assert starts==sorted(starts) and starts[0]==directory+20 and pointer+1==end
    music=[word(0xd248+2*i) for i in range(2)]
    effects=[word(0xd24c+2*i) for i in range(15)]
    assert music==[0xd26a,0xd27e]
    assert sorted(set(effects))==list(range(0xd292,0xd2d8,5))
    assert all(byte(p+19)==0 for p in music),'Unexpected music header padding'
    objectives=[{'level':i,'byte_index':byte(0xfad8+i),'mask':byte(0xfae0+i)} for i in range(8)]
    assert all(p['byte_index']<10 for p in objectives)
    ranges={'option-labels.bin':(0xe626,0xe663),'help-text.bin':(0xfd6e,0xfdc0),
            'mode-cursor-positions.bin':(0xe6de,0xe6e1),'player-mode-flags.bin':(0x9a3d,0x9a43),
            'ai-objective-tables.bin':(0xfad8,0xfae8),'audio-directories.bin':(0xd248,0xd26a),
            'music-headers.bin':(0xd26a,0xd292),'effect-headers.bin':(0xd292,0xd2d8)}
    metadata={'source_ranges':{n:{'start':s,'end_exclusive':e} for n,(s,e) in ranges.items()},
              'text_records':text,'ai_objectives':objectives,
              'music_headers':[{'source':p,'record_stride':20,'consumed_bytes':19} for p in music],
              'effect_headers':[{'command':i,'source':p,'consumed_bytes':5} for i,p in enumerate(effects)]}
    files={'menu/'+n:rom.prg[s-0x8000:e-0x8000] for n,(s,e) in ranges.items()}
    files['menu/metadata.json']=(json.dumps(metadata,indent=2)+'\n').encode()
    return files,{'text_records':10,'music_headers':2,'effect_commands':15,'unique_effect_headers':14,
                 'ai_objectives':8,'typed_bytes':sum(e-s for s,e in ranges.values())}
