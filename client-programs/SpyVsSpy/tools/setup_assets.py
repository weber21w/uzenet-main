"""Extract original UI, map and level-intro records with source provenance."""
import json


def extract_setup_data(rom):
    def byte(a): return rom.prg[a-0x8000]
    def word(a): return byte(a)|byte(a+1)<<8
    def rectangle(a):
        command=byte(a)
        if command<25: width,height=command//5+1,command%5+1
        else: width,height={25:(2,6),26:(1,6),27:(2,7),28:(1,7)}[command]
        return {'source':a,'end_exclusive':a+1+width*height,'command':command,'width':width,'height':height}
    lines=[]
    a=0x80fa
    while byte(a)!=128:
        values=list(rom.prg[a-0x8000:a-0x8000+7])
        tile,x,y,dx,dy,ex,ey=values
        assert (dx,dy) in ((0,1),(1,0))
        points=[]
        for _ in range(256):
            points.append([x,y])
            assert x<32 and y<30
            if (x+y)&255==(ex+ey)&255: break
            x,y=(x+dx)&255,(y+dy)&255
        else: raise ValueError('Unterminated original UI line')
        lines.append({'source':a,'tile':tile,'points':points})
        a+=7
    assert a==0x812b
    rectangles=[]
    a=0x812c
    while byte(a)!=128:
        row=rectangle(a+2)
        row.update(x=byte(a),y=byte(a+1),palette=2)
        assert row['end_exclusive']==a+7
        rectangles.append(row)
        a+=7
    assert a==0x8156
    bars=[rectangle(word(0x82e1+i*2)) for i in range(3)]
    assert [r['source'] for r in bars]==[0x8163,0x8170,0x817d]
    assert bars[-1]['end_exclusive']==0x818a
    documents=[rectangle(a) for a in range(0x88a3,0x88b7,5)]
    # The document directory stores low/high pointer bytes in separate arrays.
    assert [byte(0x88fc+i)|byte(0x8900+i)<<8 for i in range(4)]==[r['source'] for r in documents]
    assert [byte(0xdbe3+i) for i in range(8)]==[1<<i for i in range(8)]
    assert rectangle(0xdbde)['end_exclusive']==0xdbe3
    ranges={'ui-records.bin':(0x80ef,0x818a),'label-records.bin':(0x8261,0x826d),
            'bar-pointers.bin':(0x82e1,0x82e7),'health-glyphs.bin':(0x8867,0x886b),
            'document-rectangles.bin':(0x88a3,0x88b7),'document-directories.bin':(0x88f8,0x8904),
            'floor-captions.bin':(0xdb8c,0xdb92),'map-tile-positions.bin':(0xdbc6,0xdbd2),
            'map-rectangle-masks.bin':(0xdbde,0xdbeb),'level-intro-text.bin':(0xfb07,0xfb1b)}
    metadata={'source_ranges':{n:{'start':s,'end_exclusive':e} for n,(s,e) in ranges.items()},
              'border_lines':lines,'border_rectangles':rectangles,'bar_rectangles':bars,
              'document_rectangles':documents,'map_rectangle':rectangle(0xdbde)}
    files={'setup/'+n:rom.prg[s-0x8000:e-0x8000] for n,(s,e) in ranges.items()}
    files['setup/metadata.json']=(json.dumps(metadata,indent=2)+'\n').encode()
    return files,{'border_lines':len(lines),'border_rectangles':len(rectangles),
                 'bar_rectangles':3,'document_rectangles':4,'map_rectangles':1,'typed_bytes':sum(e-s for s,e in ranges.values())}
