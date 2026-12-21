"""Create editable full-width stage PNGs once, preserving the edited centre.

Normal builds consume these PNGs directly; they never run this importer.
"""
from pathlib import Path
from PIL import Image
R=Path(__file__).resolve().parents[1]
sources={'arena':'arene','boss':'arene','forest':'foret','plaine':'plaine','throne':'trone'}
for name,source in sources.items():
    dest=R/f'resources/gfx/panorama-{name}.png'
    if dest.exists():continue
    original=Image.open(R/f'reference/amiga-assets/stage/{source}.gif').convert('RGB')
    full=Image.new('RGB',(214,128))
    full.putdata([original.getpixel((min(319,x*3//2),y+72)) for y in range(128) for x in range(214)])
    centre=Image.open(R/f'resources/gfx/bg-{name}.png').convert('RGB')
    full.paste(centre,(26,0))
    # Restore complete pillars, including the coils removed from the cropped
    # view. Keep the custom balcony/woman and all interior hand edits.
    for y in range(128):
        for x in list(range(38))+list(range(176,214)):
            full.putpixel((x,y),original.getpixel((min(319,x*3//2),y+72)))
    full.save(dest)
    print(dest.relative_to(R))
