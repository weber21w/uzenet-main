"""Losslessly pack frontend-only indices to leave flash for the combat renderer."""
import json,re

def generate(out):
 m=json.loads((out/'frontend.json').read_text())
 frames=m['frames'];title=m['title_sequence'];menu=m['menu_sequence']
 assert title==list(range(144))
 assert all(f['offset']%256==0 and f['offset']//256<65536 for f in frames)
 assert max(menu)<256
 assert [f['palette'] for f in frames]==[3+(i&15) if i<144 else 2 for i in range(len(frames))]
 h='/* Generated lossless frontend metadata; verified against frontend.json. */\n'
 assert all(frames[i]['offset']==frames[i//16*16]['offset'] for i in range(144))
 compact=frames[:144:16]+frames[144:]
 # Images are 40 pages apart except at a few jumps, so a formula replaces the table.
 pages=[f['offset']//256 for f in compact];jumps=[(i+1,b-a-40) for i,(a,b) in enumerate(zip(pages,pages[1:])) if b-a!=40]
 assert len(jumps)<=4 and pages==[pages[0]+40*i+sum(v for k,v in jumps if i>=k) for i in range(len(pages))]
 h+=f'static u16 FrontPage(u8 i){{u16 p={pages[0]}+i*40;'+''.join(f'if(i>={k})p+={v};' for k,v in jumps)+'return p;}\n'
 h+='#define FrontPageIndex(id) ((id)<144?(id)/16:(id)-135)\n'
 h+='static const u8 mk_menu_ids[] PROGMEM={'+','.join(map(str,menu))+'};\n'
 h+='#define FrontPalette(id) ((id)<144?3+((id)&15):2)\n'
 # Only the three arena music clips are streamed by Load(). Other audio is
 # resident; retaining all 45 disk/length entries wastes program space.
 audio=(out/'audio_assets.h').read_text()
 for name in ('lengths','disk_offsets'):
  values=re.search(r'mk_audio_'+name+r'[^=]*=\{([^}]+)\}',audio)[1].split(',')[:3]
  h+='static const u32 mk_music_'+name+'[3] PROGMEM={'+','.join(values)+'};\n'
 (out/'front_compact.h').write_text(h)
