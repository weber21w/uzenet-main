"""Produce a ROM/previous/current colour comparison (diagnostic, needs Pillow)."""
import json
from pathlib import Path
from PIL import Image, ImageDraw
from emit_uzebox_assets_from_png import load_manifest, frame_pixel
from joust_color_quantizer import oklab, ramp_cost
from mode13_palette import ROLE_NTSC, ROLE_RAMPS, _NTSC_RGB, MODE13_PALETTE_RGB888, map_ntsc_color, rgb332_to_rgb888
from optimize_joust_palette import BASELINE, WEIGHTS
import joust_rom_graphics as scenery

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT/'generated'


def main():
    old_palette = [rgb332_to_rgb888(c) for c in BASELINE]
    old_ramps = {role: tuple(min(range(15), key=lambda i: sum((a-b)**2 for a,b in
                    zip(_NTSC_RGB[code], old_palette[i]))) for code in codes)
                 for role,codes in ROLE_NTSC.items()}
    def cost(role, palette, ramps):
        source = [_NTSC_RGB[c] for c in ROLE_NTSC[role]]
        mapped = [palette[i] for i in ramps[role]]
        return ramp_cost(list(map(oklab, source)), list(map(oklab, mapped)), source, mapped)
    report = {'method': 'Weighted colour error plus lost intra-ramp contrast; lower is better',
              'roles': {role: {'before': cost(role, old_palette, old_ramps),
                               'after': cost(role, MODE13_PALETTE_RGB888, ROLE_RAMPS),
                               'ramp': ROLE_RAMPS[role]} for role in WEIGHTS}}
    for version in ('before', 'after'):
        report[version] = sum(WEIGHTS[role]*row[version] for role,row in report['roles'].items())
    report['reduction_percent'] = 100*(1-report['after']/report['before'])
    (OUT/'joust_color_comparison.json').write_text(json.dumps(report, indent=2)+'\n')
    sheets, refs, _ = load_manifest(ROOT/'assets_png')
    image = Image.new('RGB', (1110, 770), (28, 28, 32))
    draw = ImageDraw.Draw(image)
    for col, label in enumerate(('7800 NTSC reference colours', 'Iteration 119 Uzebox colours', 'Current Uzebox colours')):
        draw.text((15+col*370, 12), label, fill='white')
    examples = [('Player 1', 'birds_airborne_frames', 'player_right_air_0', 'player0'),
                ('Player 2', 'birds_airborne_frames', 'player1_right_air_0', 'player1'),
                ('Enemy bird', 'birds_airborne_frames', 'bounder_right_air_0', 'bounder'),
                ('Enemy rider', 'riders_frames', 'bounder_right_rider', 'enemy_rider'),
                ('Egg', 'eggs_frames', 'egg_0', 'egg'),
                ('Lava troll', 'troll_frames', 'troll_04', 'troll')]
    for row,(label,sheet,name,role) in enumerate(examples):
        frame = refs[sheet,name]
        source = [_NTSC_RGB[c] for c in ROLE_NTSC[role]]
        colors = [source, [old_palette[i] for i in old_ramps[role]],
                  [MODE13_PALETTE_RGB888[i] for i in ROLE_RAMPS[role]]]
        for col, palette in enumerate(colors):
            x0 = col*370+15; y0 = row*82+38
            draw.text((x0, y0+2), label, fill='white')
            sprite = Image.new('RGB', (16,16), 'black')
            for y in range(frame.pixel_h):
                for x in range(frame.pixel_w):
                    index = frame_pixel(sheets[sheet], frame, x, y)
                    if index:
                        sprite.putpixel((x,y), tuple(palette[(index&3 or 3)-1]))
            image.paste(sprite.resize((128,64), Image.NEAREST), (x0+95, y0))
            for ink,rgb in enumerate(palette):
                draw.rectangle((x0+245,y0+ink*20,x0+275,y0+ink*20+15), fill=tuple(rgb))
    # Decode original display-list pixels as ROM colour codes, before mapping.
    original_map = scenery.atari_color
    try:
        scenery.atari_color = lambda code: code
        scene = scenery.paint(scenery.blank(), range(33))
    finally:
        scenery.atari_color = original_map
    for col in range(3):
        picture = Image.new('RGB', (160,184), 'black')
        for y in range(184):
            for x in range(160):
                code = scene[y][x]
                if code is None:
                    continue
                if col == 0:
                    rgb = _NTSC_RGB[code]
                elif col == 1:
                    rgb = min(old_palette, key=lambda rgb: sum((a-b)**2 for a,b in zip(_NTSC_RGB[code],rgb)))
                else:
                    rgb = MODE13_PALETTE_RGB888[map_ntsc_color(code)]
                picture.putpixel((x,y),tuple(rgb))
        image.paste(picture.resize((320,184),Image.NEAREST),(col*370+15,550))
    image.save(OUT/'joust_color_comparison.png')
    print(json.dumps({key:report[key] for key in ('before','after','reduction_percent')}, indent=2))


if __name__ == '__main__':
    main()
