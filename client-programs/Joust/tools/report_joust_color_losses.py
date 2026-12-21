"""Separate full-gamut DAC rounding from the shipping 15-slot palette choices."""
import json
from pathlib import Path
from collections import defaultdict
from PIL import Image, ImageDraw, ImageFont
from mode13_palette import (ROLE_NTSC, _NTSC_RGB, MODE13_PALETTE_RGB332,
                            MODE13_PALETTE_RGB888, BACKGROUND_DAC,
                            rgb332_to_rgb888, map_ntsc_color)

ROOT = Path(__file__).resolve().parents[1]
ROLES = ('platform','lava','player0','player1','bounder','player_rider','enemy_rider','egg')
LABELS = {0:'Black',9:'Background / rider grey',0x10:'Platform dark brown',
          0x14:'Platform olive',0x1A:'Platform gold',0x29:'Lava orange',0x32:'Lava red'}
ROLE_LABELS = dict(player0='Player 1 bird',player1='Player 2 bird',bounder='Enemy bird',
                   player_rider='Player riders / HUD',enemy_rider='Enemy riders',egg='Egg / pterry')


def main():
    hardware = [rgb332_to_rgb888(v) for v in range(256)]
    rows = []
    codes = list(BACKGROUND_DAC)
    for role in ROLES:
        codes.extend(c for c in ROLE_NTSC[role] if c not in codes)
    for code in codes:
        rgb = _NTSC_RGB[code]
        nearest = min(range(256),key=lambda v:sum((a-b)**2 for a,b in zip(rgb,hardware[v])))
        slot = map_ntsc_color(code)
        actual = MODE13_PALETTE_RGB332[slot]
        rows.append(dict(rom_ink='%02X'%code, source_rgb=rgb, nearest_rgb332='%02X'%nearest,
                         nearest_rgb=hardware[nearest], shipping_rgb332='%02X'%actual,
                         shipping_rgb=MODE13_PALETTE_RGB888[slot], slot=slot,
                         extra_palette_compromise=actual!=nearest,
                         roles=[r for r in ROLES if code in ROLE_NTSC[r]]))
    collisions = defaultdict(list)
    for row in rows:
        collisions[row['nearest_rgb332']].append(row['rom_ink'])
    groups = {}
    for name,source in [('static_background',set(BACKGROUND_DAC)-{0x29}),
                        ('background_plus_animated_lava',set(BACKGROUND_DAC)),
                        *[(r,set(ROLE_NTSC[r])) for r in ROLES]]:
        subset = [row for row in rows if int(row['rom_ink'],16) in source]
        groups[name] = dict(original_unique=len({tuple(r['source_rgb']) for r in subset}),
                            nearest_dac_unique=len({r['nearest_rgb332'] for r in subset}),
                            shipping_unique=len({r['shipping_rgb332'] for r in subset}))
    report = dict(reference='assets/atari7800_ntsc_palette.json (ProSystem NTSC RGB reference)',
                  dac='3 red bits, 3 green bits, 2 blue bits; 256 values. Nearest means minimum squared RGB distance in this reference.',
                  video_format='15 simultaneous palette entries; this is separate from DAC gamut.',
                  groups=groups, full_gamut_dac_collisions={k:v for k,v in collisions.items() if len(v)>1},
                  colors=rows, hardware_measured=False)
    (ROOT/'generated/joust_color_losses.json').write_text(json.dumps(report,indent=2)+'\n')
    image = Image.new('RGB',(1090,105+len(rows)*38),(28,28,32))
    draw = ImageDraw.Draw(image)
    try:
        font = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf',12)
    except OSError:
        font = ImageFont.load_default()
    def text(x,y,s,color='white'):
        draw.text((x,y),s,font=font,fill=color)
    text(15,10,'Original ROM colour -> nearest of ALL 256 DAC colours -> current local build')
    text(15,30,'Background: 6 -> 6 -> 6. With animated lava orange: 7 -> 7 -> 7.')
    for x,label in ((15,'ROM / element'),(365,'Original RGB'),(560,'Nearest DAC'),(755,'Current build'),(950,'Extra change')):
        text(x,60,label)
    for n,row in enumerate(rows):
        y=85+n*38;code=int(row['rom_ink'],16)
        label=LABELS.get(code,', '.join(ROLE_LABELS.get(r,r) for r in row['roles']))
        text(15,y+7,row['rom_ink']+' '+label[:42])
        for x,key in ((365,'source_rgb'),(560,'nearest_rgb'),(755,'shipping_rgb')):
            rgb=tuple(row[key]);draw.rectangle((x,y,x+38,y+27),fill=rgb,outline=(150,150,150))
            text(x+45,y+7,'#%02X%02X%02X'%rgb)
        text(950,y+7,'Palette choice' if row['extra_palette_compromise'] else 'None',
             (255,190,100) if row['extra_palette_compromise'] else (150,230,170))
    image.save(ROOT/'generated/joust_color_losses.png')
    print(json.dumps(dict(groups=groups,dac_collisions=report['full_gamut_dac_collisions']),indent=2))


if __name__ == '__main__':
    main()
