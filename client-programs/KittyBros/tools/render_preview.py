"""Convert production-renderer framebuffer samples into a nearest-neighbor preview.

First compile/run tests/render_test.c with -Itests/render_include.
Requires Pillow on the host; the game build has no Pillow dependency.
"""
from pathlib import Path
from PIL import Image

root=Path(__file__).resolve().parents[1]
frames=[]
for name in ['title','game']:
    with Image.open(root/f'build/{name}-preview.ppm') as source:
        frames.append(source.resize((source.width*3,source.height*3),Image.Resampling.NEAREST))
preview=Image.new('RGB',(sum(frame.width for frame in frames),frames[0].height))
offset=0
for frame in frames:
    preview.paste(frame,(offset,0)); offset+=frame.width
path=root/'build/kittybros-preview.png'
preview.save(path)
print(path)
