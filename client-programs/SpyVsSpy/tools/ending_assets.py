"""Original ending phase tables, airport rows/attributes and result strings."""
import json


def extract_ending_data(rom):
    ranges={}
    for name,a in zip(('frames','alternate-frames','frame-last','steps','dy','dx','frame-rate','move-rate','x-rate'),
                      range(0xea89,0xeb4f,22)):
        ranges[name+'.bin']=(a,a+22)
    ranges.update({'airport-rows.bin':(0xebc6,0xed3f),'airport-attributes.bin':(0xed3f,0xed48),
        'result-labels.bin':(0xfbe0,0xfbeb),'push-button.bin':(0xfde6,0xfdf2),'mode-labels.bin':(0xfe1d,0xfe44)})
    files={f'ending/{name}':rom.prg[a-0x8000:b-0x8000] for name,(a,b) in ranges.items()}
    rows=files['ending/airport-rows.bin'];assert len(rows)==13*29
    assert all(rows[i+28]==0x80 and 0x80 not in rows[i:i+28] for i in range(0,len(rows),29))
    assert files['ending/airport-attributes.bin'][0]==8
    assert files['ending/push-button.bin'][-1]==0x80
    metadata={'source_ranges':{name:{'start':a,'end_exclusive':b,'rom_file_offset':16+a-0x8000} for name,(a,b) in ranges.items()},
        'phases':22,'airport_rows':13,'row_glyphs':28,'row_stride':29,'row_terminator':0x80,
        'mode_pointers':[int.from_bytes(rom.prg[0x7e1d+i*2:0x7e1f+i*2],'little') for i in range(4)],
        'conversion':'Unmodified source glyph, attribute and animation bytes; byte-wrapped fixed-point arithmetic.',
        'runtime_storage':'Original PRG in the single padded UZE; typed files are intermediate build products.'}
    assert all(0xfe25<=v<0xfe44 for v in metadata['mode_pointers'])
    files['ending/metadata.json']=(json.dumps(metadata,indent=2)+'\n').encode()
    return files,{'typed_bytes':sum(b-a for a,b in ranges.values()),'animation_phases':22,'airport_rows':13}
