"""Verify every embedded matchup copy plan against its lossless sprite banks."""
from pathlib import Path
import hashlib,json,os,pickle,re,struct
ROOT=Path(__file__).resolve().parents[1]
OUT=Path(os.environ.get('SAMSHO4_TEST_OUT',ROOT/'build/samsho4'))
def main():
    data=(OUT/'WALK.DAT').read_bytes();meta=json.loads((OUT/'assets.json').read_text())
    header=(OUT/'samsho4_frontend.h').read_text()+(OUT/'samsho4_combat_offset.h').read_text()+(OUT/'frames.inc').read_text()
    def define(name):return int(re.search(r'#define '+name+r' (\d+)',header)[1])
    directory=meta['archive_audio_directory']+define('SS4_SOUND_DIRECTORY')-0x3cf000
    if (OUT/'graphics-source.json').exists():
        source=json.loads((OUT/'graphics-source.json').read_text())
        index=json.loads((OUT/'matchup-graphics-index.json').read_text())
        flat,_,_,_=pickle.loads(Path(source['flat_cache']).read_bytes())
        cache=Path(index['directory']);key=index['key'];count=len(index['counts'])
        variants=[pickle.loads((cache/f'{f}-{o}-{key}.pkl').read_bytes()) for f in range(count) for o in range(count)]
        graphics=(*flat,variants,index['pose_starts'])
    else:
        graphics=pickle.loads((ROOT/'build/arcade-captures/fighter-assets-all-executions.pkl').read_bytes())
    variants=graphics[8];sound=json.loads((OUT/'sound-reference.json').read_text())
    native_audio=(OUT/'no-contest-sound.bin').read_bytes();n=13;cases=[]
    system_audio=(OUT/'system-sound.bin').read_bytes()
    guard_audio=(OUT/'guard-sound.bin').read_bytes()
    down_audio=(OUT/'down-sound.bin').read_bytes()
    leap_audio=(OUT/'leap-sound.bin').read_bytes()
    system_directory=(sound['count']+1)*8
    for a in range(n):
        for b in range(n):
            source,count=struct.unpack_from('<II',data,directory+(a*n+b)*8)
            delta=struct.unpack_from('<I',data,source)[0]
            assert delta==(len(variants[a*n+b][0][0])+15)&~15
            memory=bytearray(0x400000)
            copies=[struct.unpack_from('<III',data,source+4+index*12) for index in range(count)]
            assert [copy[0] for copy in copies]==sorted(copy[0] for copy in copies)
            assert source+4+count*12<=min(copy[0] for copy in copies)
            for index in range(count):
                start,destination,size=struct.unpack_from('<III',data,source+4+index*12)
                assert size and start+size<=len(data) and destination+size<=len(memory)
                assert not (destination<meta['audio_music_slot']+min(max(meta['audio_music_sizes']),0x396000-meta['audio_music_slot']) and destination+size>meta['audio_music_slot']),('Music overwritten',a,b,destination,size)
                memory[destination:destination+size]=data[start:start+size]
            for slot,(fighter,opponent) in enumerate(((a,b),(b,a))):
                variant=variants[fighter*n+opponent];banks,bounds,descriptors,report=variant[:4]
                if slot and a==b:
                    descriptors=variant[4]
                    if len(variant)>5:bounds=variant[5]
                assert report['passed']
                pixels=banks[int(bool(slot and a==b))]
                target=meta['sprite_offset']+(delta if slot else 0)
                assert memory[target:target+len(pixels)]==pixels,(a,b,slot,'pixels')
                target=define('SS4_COMBAT_OFFSET')+slot*define('SS4_COMBAT_STRIDE')
                start=graphics[6][fighter];end=graphics[6][fighter+1] if fighter+1<n else len(graphics[5])
                assert memory[target:target+end-start]==graphics[5][start:end],(a,b,slot,'combat')
                target=meta['row_bounds_offset']+slot*define('SS4_BOUNDS_STRIDE')
                assert memory[target:target+len(bounds)]==bounds,(a,b,slot,'bounds')
                target=define('FRAME_TABLE_OFFSET')+slot*define('SS4_DESCRIPTOR_BYTES')
                assert memory[target:target+len(descriptors)]==descriptors,(a,b,slot,'descriptors')
                entry=sound['executions'][fighter][opponent]
                cue=sound['common']['NO_CONTEST0']+slot
                address,pairs=struct.unpack_from('<IH',memory,0x396000+cue*8)
                if entry:
                    expected=native_audio[entry['offset']:entry['offset']+entry['bytes']]
                    assert pairs*2==len(expected) and memory[address:address+len(expected)]==expected,(a,b,slot,'audio')
                else:assert not address and not pairs,(a,b,slot,'boss execution')
                fighter_name=tuple(sound['fighters'])[fighter]
                for kind,entry in enumerate(sound['system_effects'][fighter_name]):
                    for phase,cue in enumerate(entry['clips']):
                        address,pairs=struct.unpack_from('<IH',memory,0x396000+system_directory+(slot*28+kind*7+phase)*8)
                        if cue:
                            expected=system_audio[cue['offset']:cue['offset']+cue['bytes']]
                            assert pairs*2==len(expected) and memory[address:address+len(expected)]==expected,(a,b,slot,kind,phase,'system audio')
                        else:assert not address and not pairs
                for column,cue in enumerate(sound['guard_effects'][fighter_name]):
                    if not cue:continue
                    kind=0 if column==4 else column if column<2 else 2;phase=1 if column==4 else 0 if column<2 else column-2
                    address,pairs=struct.unpack_from('<IH',memory,0x396000+system_directory+464+(slot*6+kind*2+phase)*8)
                    expected=guard_audio[cue['offset']:cue['offset']+cue['bytes']]
                    assert pairs*2==len(expected) and memory[address:address+len(expected)]==expected,(a,b,slot,column,'guard audio')
                for phase,cue in enumerate(sound['down_effects'][fighter_name]):
                    address,pairs=struct.unpack_from('<IH',memory,0x396000+system_directory+560+(slot*4+phase)*8)
                    if cue:
                        expected=down_audio[cue['offset']:cue['offset']+cue['bytes']]
                        assert pairs*2==len(expected) and memory[address:address+len(expected)]==expected,(a,b,slot,phase,'down audio')
                    else:assert not address and not pairs
                for phase,cue in enumerate(sound['leap_effects'][fighter_name]):
                    address,pairs=struct.unpack_from('<IH',memory,0x396000+system_directory+624+(slot*2+phase)*8)
                    if cue:
                        expected=leap_audio[cue['offset']:cue['offset']+cue['bytes']]
                        assert pairs*2==len(expected) and memory[address:address+len(expected)]==expected,(a,b,slot,phase,'leap audio')
                    else:assert not address and not pairs
            cases.append(dict(player=a,opponent=b,graphics_delta=delta,copies=count))
    rom=(OUT/'SAMSHO4.uze').read_bytes()
    assert rom[61952:]==data
    report=dict(passed=True,rom_sha256=hashlib.sha256(rom).hexdigest(),matchups=len(cases),regular_execution_pairs=sum(e is not None for row in sound['executions'] for e in row),cases=cases)
    (OUT/'matchup-package-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    print('Verified',len(cases),'embedded matchup plans, both controllers and all execution audio')
if __name__=='__main__':main()
