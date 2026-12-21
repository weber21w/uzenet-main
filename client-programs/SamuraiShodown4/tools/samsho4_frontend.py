"""Compose the Uzebox frontend from the arcade logo and fighter portraits."""
import json
from pathlib import Path
import textwrap

import numpy as np
from PIL import Image, ImageDraw, ImageFont

WIDTH, HEIGHT = 160, 128
CURSOR_WIDTH, CURSOR_HEIGHT = 20, 6
CURSOR_X = (2, 42)
CURSOR_Y = (35, 57, 79, 101)
SELECT_COLUMNS = 4
DUEL_WIDTH, DUEL_HEIGHT, DUEL_TOP = 76, 52, 19
DUEL_GRID_Y, DUEL_GRID_ROW = 72, 11
DUEL_FRAMES = 4

INK = (0, 0, 0)
PANEL = (36, 36, 85)
BLUE = (36, 108, 170)
RED = (182, 36, 0)
GOLD = (219, 182, 85)
IVORY = (255, 255, 255)
MUTED = (146, 146, 170)


FIGHTERS = (
    ("HAOHMARU", (192, 82, 226, 112)),
    ("GENJURO", (95, 82, 129, 112)),
    ("KAZUKI", (192, 32, 226, 64)),
    ("JUBEI", (192, 177, 226, 210)),
    ("SOGETSU", (87, 25, 137, 71)),
    ("KYOSHIRO", (47, 177, 81, 210)),
    ("UKYO", (95, 127, 129, 160)),
    ("SHIZUMARU", (239, 120, 281, 164)),
    ("CHARLOTTE", (239, 23, 281, 70)),
    ("GAIRA", (46, 123, 86, 165)),
    ("HANZO", (91, 171, 133, 213)),
    ("AMAKUSA", (139, 25, 181, 71)),
    ("ZANKURO", None),
)

# The same five-column glyphs used by the game's native error/name renderer.
FONT = (
    (126,9,9,9,126),(127,73,73,73,54),(62,65,65,65,34),(127,65,65,65,62),
    (127,73,73,73,65),(127,9,9,9,1),(62,65,73,73,122),(127,8,8,8,127),
    (0,65,127,65,0),(48,64,65,63,1),(127,8,20,34,65),(127,64,64,64,64),
    (127,2,12,2,127),(127,2,4,8,127),(62,65,65,65,62),(127,9,9,9,6),
    (62,65,81,33,94),(127,9,25,41,70),(70,73,73,73,49),(1,1,127,1,1),
    (63,64,64,64,63),(31,32,64,32,31),(63,64,56,64,63),(99,20,8,20,99),
    (3,4,120,4,3),(97,81,73,69,67),(62,81,73,69,62),(0,66,127,64,0),
    (66,97,81,73,70),(33,65,69,75,49),(24,20,18,127,16),(39,69,69,69,57),
    (60,74,73,73,48),(1,113,9,5,3),(54,73,73,73,54),(6,73,73,41,30),
)
GLYPHS = dict(zip("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789", FONT))
GLYPHS.update({" ":(0,0,0,0,0), ".":(0,96,96,0,0), ",":(0,80,48,0,0),
               "'":(0,3,0,0,0), "!":(0,0,95,0,0), "?":(2,1,81,9,6),
               "-":(8,8,8,8,8), ":":(0,54,54,0,0), ";":(0,86,54,0,0)})


def original_text(fighter, kind):
    manifest = Path(__file__).resolve().parents[1] / "assets/samsho4-dialogue.json"
    return json.loads(manifest.read_text())[fighter][kind]


def text_lines(text):
    return textwrap.wrap(text, width=25, break_long_words=True, break_on_hyphens=False)


def pixel_text(image, lines, top, color=IVORY):
    for line, text in enumerate(lines):
        x = (WIDTH - (len(text) * 6 - 1)) // 2
        for char in text:
            for dx, bits in enumerate(GLYPHS[char]):
                for dy in range(7):
                    if bits & (1 << dy):
                        image.putpixel((x + dx, top + line * 9 + dy), color)
            x += 6


def speech_panel(text):
    lines = text_lines(text)
    panel = Image.new("RGBA", (WIDTH, len(lines) * 9 + 8), (*PANEL, 255))
    draw = ImageDraw.Draw(panel)
    draw.rectangle((1, 0, WIDTH - 2, panel.height - 1), outline=GOLD, width=1)
    pixel_text(panel, lines, 4, (*IVORY, 255))
    return panel


def ending_page(source, entry):
    image = Image.open(source).convert("RGB")
    page = Image.new("RGB", (WIDTH, HEIGHT), INK)
    if entry.get("native_text"):
        # These three arcade closing captions use Japanese sprite glyphs.
        # Reflow their original pixels at native size to preserve the wording.
        x, y, width, height = entry["native_text"]
        mask = np.min(np.array(image.crop((x, y, x + width, y + height))), axis=2) > 200
        for line, start in enumerate(range(0, width, 128)):
            letters = Image.fromarray(np.uint8(mask[:, start:start + 128]) * 255)
            page.paste(IVORY, ((WIDTH - letters.width) // 2, 48 + line * 24), letters)
        return page
    lines = text_lines(entry["text"])
    if not lines:
        page.paste(image.crop((0, 0, 320, 216)).resize((160, 112), Image.Resampling.NEAREST), (0, 16))
        return page
    white = np.min(np.asarray(image), axis=2) > 220
    bubble = np.any(white[:90].sum(axis=1) > 150)
    clean = image.copy()
    draw = ImageDraw.Draw(clean)
    for x, y, width, height in entry["bounds"]:
        draw.rectangle((x, y, x + width, y + height), fill=INK)
    if len(lines) >= 7 or np.count_nonzero(np.max(np.asarray(clean)[:216], axis=2) > 32) < 1800:
        pixel_text(page, lines, 16 + (112 - len(lines) * 9) // 2)
        return page
    text_height = len(lines) * 9 + 8
    art_height = 112 - text_height
    if art_height < 8:
        raise ValueError(f"Ending text exceeds the native page: {source}")
    top = 80 if bubble else 0
    bottom = 216 if bubble else min((box[1] for box in entry["bounds"]), default=216)
    if bottom < 80:
        bottom = 216
    art = clean.crop((0, top, 320, bottom)).resize((160, art_height), Image.Resampling.NEAREST)
    page.paste(art, (0, 16))
    pixel_text(page, lines, 16 + art_height + 4)
    return page

def label(draw, x, y, value, size, color):
    try:
        font = ImageFont.truetype("DejaVuSans-Bold.ttf", size)
    except OSError:
        font = ImageFont.load_default()
    left, top, right, _ = draw.textbbox((0, 0), value, font=font)
    draw.text((x - (left + right) // 2, y - top), value, font=font, fill=color)


def pages(directory, zankuro):
    title = Image.new("RGB", (WIDTH, HEIGHT), INK)
    logo = Image.open(directory / "title.png").convert("RGB").crop((0, 8, 320, 140))
    title.paste(logo.resize((152, 66), Image.Resampling.LANCZOS), (4, 21))
    draw = ImageDraw.Draw(title)
    draw.rectangle((4, 21, 155, 86), outline=GOLD)
    for x, option in ((28, "SINGLE"), (80, "VERSUS"), (132, "UZENET")):
        draw.rectangle((x - 23, 95, x + 22, 118), outline=GOLD, fill=PANEL)
        label(draw, x, 99, option, 9, IVORY)

    select = Image.new("RGB", (WIDTH, HEIGHT), INK)
    draw = ImageDraw.Draw(select)
    draw.line((7, 18, 152, 18), fill=GOLD)
    label(draw, 80, 6, "SELECT FIGHTER", 13, IVORY)
    roster = Image.open(directory / "select.png").convert("RGB")
    for index, (name, portrait) in enumerate(FIGHTERS):
        x = 20 + index % SELECT_COLUMNS * 40
        y = 19 + index // SELECT_COLUMNS * 22
        draw.rectangle((x - 19, y, x + 18, y + 21), fill=PANEL, outline=MUTED)
        if portrait:
            art = roster.crop(portrait).resize((24, 9), Image.Resampling.NEAREST)
            select.paste(art, (x - 12, y + 1))
        else:
            art = zankuro.crop((zankuro.width // 5, 0, zankuro.width * 4 // 5,
                                zankuro.height // 2)).resize((24, 9), Image.Resampling.LANCZOS)
            select.paste(art, (x - 12, y + 1), art)
        draw.rectangle((x - 13, y, x + 12, y + 10), outline=GOLD)
        label(draw, x, y + 10, name, 6, IVORY)
    label(draw, 80, 120, "A / START  CONFIRM     B  BACK", 8, MUTED)

    cursors = []
    for player, color in enumerate((BLUE, RED), 1):
        for locked in (False, True):
            cursor = Image.new("RGB", (CURSOR_WIDTH, CURSOR_HEIGHT), INK)
            draw = ImageDraw.Draw(cursor)
            draw.rectangle((0, 0, CURSOR_WIDTH - 1, CURSOR_HEIGHT - 1),
                           fill=color, outline=GOLD if locked else color)
            label(draw, CURSOR_WIDTH // 2, 0, f"P{player}", 6, IVORY)
            cursors.append(cursor)
    marker = Image.new("RGB", (CURSOR_WIDTH, CURSOR_HEIGHT), INK)
    ImageDraw.Draw(marker).polygon(((6, 1), (13, 1), (10, 5), (9, 5)), fill=GOLD)
    cursors.append(marker)
    return title, select, cursors


def dialogue_pages(directory, kind):
    for name, _ in FIGHTERS:
        if name == "ZANKURO":
            continue
        for index, entry in enumerate(original_text(name.lower(), kind), 1):
            source = directory / name.lower() / f"{kind}-{index:02d}.png"
            page = ending_page(source, entry)
            yield f"dialogue-{name.lower()}-{source.stem}", page


def versus(directory, zankuro, idle_poses, out, dac, palette_rgb, nearest, packed):
    roster = Image.open(directory / "select.png").convert("RGB")
    portraits = [roster.crop(box) if box else
                 zankuro.crop((0, 0, zankuro.width, zankuro.height // 2))
                 for _, box in FIGHTERS]
    screen = Image.new("RGB", (WIDTH, HEIGHT), INK)
    draw = ImageDraw.Draw(screen)
    label(draw, 80, 120, "A / START  LOCK     B  BACK", 8, MUTED)
    for index, portrait in enumerate(portraits):
        x = index % SELECT_COLUMNS * 40
        y = DUEL_GRID_Y + index // SELECT_COLUMNS * DUEL_GRID_ROW
        draw.rectangle((x, y, x + 39, y + DUEL_GRID_ROW - 1), outline=MUTED, fill=PANEL)
        thumb = portrait.resize((20, 9), Image.Resampling.LANCZOS)
        screen.paste(thumb, (x + 10, y + 1), thumb if thumb.mode == "RGBA" else None)
    # Keep the UI and both fighters on one palette so neither player's
    # selection changes the other player's colors.
    palette = dac(np.array([
        INK, PANEL, BLUE, RED, GOLD, IVORY, MUTED, (36, 36, 0), (73, 36, 0),
        (146, 73, 0), (219, 109, 85), (255, 219, 170), (146, 146, 255),
        (73, 73, 170), (36, 109, 85), INK,
    ], dtype=np.uint16))
    rgb = palette_rgb(palette)
    indices = nearest(np.array(screen), rgb[:15])
    background = bytearray(packed(np.pad(indices, ((0, 0), (120, 120)))))
    background[:16] = palette.astype(np.uint8).tobytes()
    atlas = bytearray()
    preview = Image.fromarray(rgb[indices].astype(np.uint8))
    for side, color in enumerate((BLUE, RED)):
        for index, ((name, _), portrait, poses) in enumerate(zip(FIGHTERS, portraits, idle_poses)):
            scale = min(1, 38 / max(pose[0][0] for pose in poses),
                        39 / max(pose[0][1] for pose in poses))
            for frame, ((width, height), dx, dy, variants) in enumerate(poses):
                panel = Image.new("RGB", (DUEL_WIDTH, DUEL_HEIGHT), INK)
                draw = ImageDraw.Draw(panel)
                draw.rectangle((0, 0, DUEL_WIDTH - 1, DUEL_HEIGHT - 1), fill=PANEL, outline=color)
                portrait_x = 46 if side else 2
                draw.rectangle((portrait_x, 3, portrait_x + 27, 35), outline=GOLD, fill=INK)
                art = portrait.resize((26, 31), Image.Resampling.LANCZOS)
                panel.paste(art, (portrait_x + 1, 4), art if art.mode == "RGBA" else None)
                sprite = Image.fromarray(variants[0]).resize(
                    (round(width * scale), round(height * scale)), Image.Resampling.NEAREST)
                if side:
                    sprite = sprite.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
                center = 22 if side else 54
                x = max(2 if side else 31, min((45 if side else 74) - sprite.width,
                        center - sprite.width // 2 + round(dx * scale) * (1 - 2 * side)))
                y = max(1, min(40 - sprite.height, 38 - sprite.height + round(dy * scale)))
                panel.paste(sprite, (x, y), sprite)
                label(draw, DUEL_WIDTH // 2, 42, name, 9, IVORY)
                pixels = nearest(np.array(panel), rgb[1:]) + 1
                atlas.extend(packed(pixels))
                if index == side and frame == 0:
                    preview.paste(Image.fromarray(rgb[pixels].astype(np.uint8)),
                                  (side * (WIDTH - DUEL_WIDTH), DUEL_TOP))
    preview.save(out / "versus-select-preview.png")
    return background, atlas


def encode(directory, dialogue, zankuro, out, dac, palette_rgb, nearest, packed):
    title, select, cursors = pages(directory, zankuro)
    fixed = list(dict.fromkeys(int(c) for c in dac(np.array(
        [INK, PANEL, BLUE, RED, GOLD, IVORY, MUTED], dtype=np.uint16))))
    encoded = []
    for name, page in (("title", title), ("select", select), *dialogue_pages(dialogue, "ending")):
        samples = np.array(page)
        base = fixed if name in ("title", "select") else [0, 255]
        extra = page.quantize(colors=15 - len(base), method=Image.Quantize.MEDIANCUT)
        colors = [*base]
        candidates = dac(np.array(extra.getpalette(), dtype=np.uint16).reshape(-1, 3))
        colors.extend(int(c) for c in dict.fromkeys(candidates) if c not in base)
        palette = np.array((colors + [0] * 15)[:15] + [0], dtype=np.uint16)
        rgb = palette_rgb(palette)
        indices = nearest(samples, rgb[:len(colors)])
        data = bytearray(packed(np.pad(indices, ((0, 0), (120, 120)))))
        data[:16] = palette.astype(np.uint8).tobytes()
        encoded.append(data)
        Image.fromarray(rgb[indices].astype(np.uint8)).save(out / f"{name}-preview.png")
        if name == "select":
            markers = b"".join(packed(nearest(np.array(cursor), rgb[:len(colors)]))
                               for cursor in cursors)
    title_data, select_data, *story_data = encoded
    return b"".join((title_data, select_data, markers)), b"".join(story_data)
