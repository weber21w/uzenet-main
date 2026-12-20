"""Create an exact four-color, RGB332-compatible video frame preview."""
from pathlib import Path
import json
from PIL import Image, ImageDraw, ImageFont, ImageOps

ROOT = Path(__file__).resolve().parent
source = Image.open(ROOT / "fox-original.jpg").convert("RGB")
crop = ImageOps.fit(source, (1024, 768), centering=(0.3, 0.5))
small = crop.resize((128, 96), Image.Resampling.LANCZOS)
adaptive = small.quantize(colors=4, method=Image.Quantize.MAXCOVERAGE, kmeans=8)
colors = adaptive.getpalette()[:12]

# Uzebox DAC: RRR in bits 0..2, GGG in 3..5, BB in 6..7.
def dac(rgb):
    r, g, b = rgb
    return round(r * 7 / 255) | (round(g * 7 / 255) << 3) | (round(b * 3 / 255) << 6)

def rgb(code):
    return (round((code & 7) * 255 / 7),
            round(((code >> 3) & 7) * 255 / 7),
            round((code >> 6) * 255 / 3))

codes = [dac(colors[i:i + 3]) for i in range(0, 12, 3)]
assert len(set(codes)) == 4
palette = Image.new("P", (1, 1))
palette.putpalette([v for code in codes for v in rgb(code)] * 64)
indexed = small.quantize(palette=palette, dither=Image.Dither.FLOYDSTEINBERG)
pixels = list(indexed.getdata())
# Repeated palette entries may return an index above 3; canonicalize indices.
pixels = [p % 4 for p in pixels]
indexed.putdata(pixels)
assert indexed.size == (128, 96) and len(indexed.getcolors()) == 4
indexed.save(ROOT / "fox-128x96-4color.png")
enlarged = indexed.convert("RGB").resize((768, 576), Image.Resampling.NEAREST)
enlarged.save(ROOT / "fox-128x96-4color-enlarged.png")

packed = bytes((pixels[i] << 6) | (pixels[i + 1] << 4) |
               (pixels[i + 2] << 2) | pixels[i + 3]
               for i in range(0, len(pixels), 4))
assert len(packed) == 3072
(ROOT / "fox-frame.2bpp").write_bytes(packed)
(ROOT / "fox-palette.rgb332").write_bytes(bytes(codes))

font_path = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
font = ImageFont.truetype(font_path, 18)
caption = ImageFont.truetype(font_path, 14)
comparison = Image.new("RGB", (1056, 460), "#171c23")
draw = ImageDraw.Draw(comparison)
draw.text((12, 12), "Original photograph (same crop)", font=font, fill="white")
draw.text((540, 12), "128 x 96 / 4 colors / enlarged 4x", font=font, fill="white")
comparison.paste(crop.resize((512, 384), Image.Resampling.LANCZOS), (12, 44))
comparison.paste(indexed.convert("RGB").resize((512, 384), Image.Resampling.NEAREST), (540, 44))
draw.text((12, 438), "Photo: John Sarvis / USFWS, public domain", font=caption, fill="#bac5d3")
draw.text((540, 438), "3,072 bytes/frame + 4-byte RGB332 palette", font=caption, fill="#bac5d3")
comparison.save(ROOT / "fox-comparison.png")

report = {
    "source": "https://commons.wikimedia.org/wiki/File:Red_fox_detailed_photo.jpg",
    "credit": "John Sarvis / U.S. Fish and Wildlife Service; public domain",
    "size": [128, 96], "colors": 4, "dither": "Floyd-Steinberg",
    "palette_rgb332": codes, "palette_rgb": [rgb(c) for c in codes],
    "frame_bytes": len(packed), "palette_bytes": 4,
    "note": "Static encoding example; video scanout, compression and timing unimplemented."
}
(ROOT / "fox-conversion.json").write_text(json.dumps(report, indent=2) + "\n")
print(json.dumps(report))
