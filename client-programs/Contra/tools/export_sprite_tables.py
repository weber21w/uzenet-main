"""Copy the sprite tables from build/jungle/sprites.h into src/avr/runtime_data.inc
and the opaque-sprite constants the renderer needs into src/avr/sprite_layout.inc."""
import re
import build_jungle as B
S=(B.OUT/'sprites.h').read_text();T=B.ROOT/'src/avr/runtime_data.inc';t=T.read_text()
first=int(re.search(r'OPAQUE_SPRITE_FIRST (\d+)',S)[1])
def table(name):return [int(v) for v in re.search(r'sprite_'+name+r'\[\d*\] PROGMEM=\{([^}]*)\}',S)[1].split(',')]
# Opaque tiles all share one size, so the assembly tables stop before them.
# sprite_origin packs left (-10 to 4, even) and top (-14 to 17) in one byte.
origin=[(l+10)<<4|(t+14) for l,t in zip(table('left')[:first],table('top')[:first])]
assert all(not l&1 and 0<=l+10<16 and 0<=t+14<32 for l,t in zip(table('left')[:first],table('top')[:first]))
assert all((w,h,l,t)==(8,16,-8,-8) for w,h,l,t in list(zip(*map(table,('width','height','left','top'))))[first:])
for name in ('code_to_id','origin','pixels','height','width','offsets'):
    name='sprite_'+name
    values=origin if name=='sprite_origin' else table(name[7:]);size=2 if name=='sprite_offsets' else 1
    if name=='sprite_code_to_id':values=values[:max(i for i,v in enumerate(values) if v)+1]
    elif name!='sprite_pixels':values=values[:first]
    t,n=re.subn(r'(\t\.size\t'+name+r', )\d+\n'+name+r':\n(?:\t\.(?:byte|word)\t-?\d+\n|\t\.zero\t\d+\n)+',
        lambda m:m[1]+str(len(values)*size)+'\n'+name+':\n'+''.join(f'\t.{"word" if size==2 else "byte"}\t{v}\n' for v in values),t)
    assert n==1,name
T.write_text(t)
offsets=re.search(r'sprite_offsets\[\] PROGMEM=\{([^}]*)',S)[1].split(',')
(B.ROOT/'src/avr/sprite_layout.inc').write_text('/* Generated: opaque tiles follow the transparent sprites, 128 bytes each. */\n'
    f'#define OPAQUE_SPRITE_FIRST {first}\n#define OPAQUE_SPRITE_OFFSET {offsets[first]}\n')
assert all(int(o)==int(offsets[first])+i*128 for i,o in enumerate(offsets[first:]))
print('sprites',len(offsets),'opaque from',first,'pixels at',offsets[first])
