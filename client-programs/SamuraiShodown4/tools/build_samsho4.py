"""Capture and package the Samurai Shodown IV Slash port."""
import argparse
import hashlib
import json
import os
import pickle
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image

from samsho4_graphics import NeoGeoGraphics
from samsho4_combat import Exporter, SYSTEM_PLAN, SYSTEM_GUARD_PLAN, clean_cycle, clip, draw_pose, long, trace
from samsho4_special_commands import DIRECT, DIRECT_ALIASES, RISING, direct_cases, encode_plan, direct_capture_options
from samsho4_sound import export_sound
from samsho4_executions import EXECUTION_SETUPS,execution_setup
from samsho4_music import export_music, CUTS, STAGE_TRACK
from samsho4_frontend import (CURSOR_HEIGHT, CURSOR_WIDTH, CURSOR_X, CURSOR_Y,
                              DUEL_FRAMES, DUEL_GRID_ROW, DUEL_GRID_Y, DUEL_HEIGHT,
                              DUEL_TOP, DUEL_WIDTH, SELECT_COLUMNS, encode, original_text,
                              speech_panel, versus)

ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT / "build/audio-fifo"
OUT = ROOT / "build/samsho4"
ROMS = ROOT / "assets/arcade-rom"
SOUND_SLOT = 0x396000
# Rows of each stage above its resting view, shown when the camera pans up
# (the arcade pans up to about 156 of its pixels). They sit below the sound
# bank, where the music used to end.
STAGE_HEADROOM = 84
HEADROOM_BYTES = 200 * STAGE_HEADROOM
# Each stage's battle palette (16 bytes) sits just before its headroom rows.
HEADROOM_SLOT = ((SOUND_SLOT - HEADROOM_BYTES - 16) & ~255) + 16
MUSIC_GAP = 0x3d6400  # Between the framebuffers.
BATTLE_MUSIC_TAIL = 0x3e6400  # After the second 128-line, 200-byte framebuffer.
SOUND_LIMIT = 0x3cf000  # Boot directory starts here.
ROSTER = (("haohmaru", 0), ("genjuro", 7), ("kazuki", 16), ("jubei", 12), ("sogetsu", 17), ("kyoshiro", 5), ("ukyo", 6),
          ("shizumaru", 9), ("charlotte", 14), ("gaira", 10), ("hanzo", 3), ("amakusa", 11), ("zankuro", 13))
STORY_COUNT = 12

def capture(directory, script, seconds, record_music=False, **settings):
    directory.mkdir()
    rompath = directory / "roms"
    rompath.mkdir()
    for name in ("samsho4", "neogeo"):
        (rompath / name).symlink_to(ROMS, target_is_directory=True)
    env = dict(os.environ, SAMSHO4_CAPTURE_DIR=str(directory),
               SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", **settings)
    mame = os.environ.get("MAME") or shutil.which("mame") or "/usr/games/mame"
    subprocess.run([
        mame, "samsho4", "-rompath", str(rompath), "-noreadconfig",
        "-video", "none", "-sound", "none", "-nothrottle", "-skip_gameinfo",
        "-autoboot_script", str(ROOT / "tools" / script),
        "-seconds_to_run", str(seconds), "-cfg_directory", str(directory / "cfg"),
        *(["-samplerate", "48000", "-wavwrite", str(directory / "music.wav")] if record_music else []),
        "-nvram_directory", str(directory / "nvram"),
    ], cwd=directory, env=env, check=True)


def dac(rgb):
    rgb = np.asarray(rgb, dtype=np.uint16)
    r, g, b = np.moveaxis(rgb, -1, 0)
    return (r * 7 + 127) // 255 | ((g * 7 + 127) // 255) << 3 | ((b * 3 + 127) // 255) << 6


def palette_rgb(palette):
    return np.stack(((palette & 7) * 255 // 7, ((palette >> 3) & 7) * 255 // 7,
                     (palette >> 6) * 85), axis=-1)


def nearest(rgb, colors):
    delta = np.asarray(rgb, dtype=np.int32)[:, :, None] - colors
    return np.argmin((delta * delta).sum(axis=-1), axis=-1).astype(np.uint8)


def packed(indices):
    return ((indices[:, ::2] << 4) | indices[:, 1::2]).tobytes()


def bounds(indices):
    data = bytearray((len(indices) + 7) // 8 * 16)
    for y, row in enumerate(indices):
        pairs = np.flatnonzero(row[::2] | row[1::2])
        if len(pairs):
            data[y * 2:y * 2 + 2] = bytes((int(pairs[0] * 2), int((pairs[-1] + 1) * 2)))
    return data


def tornado_art(neo, directory):
    frames = []
    for first in (0x20b278, 0x20b2c4, 0x208836):
        step = 10
        for pointer in range(first, first + 6 * step, step):
            source = directory / f"tornado-{pointer:08x}.bin"
            raw = np.fromfile(source, dtype="<u2")
            sprites = raw[4096:].reshape(382, 67)
            roots = [i for i, row in enumerate(sprites) if i >= 110 and row[1] & 63
                     and not row[1] & 64 and row[1] != 0x5555 and 0x8e in row[4::2] >> 8]
            if not roots:
                raise ValueError(f"Missing tornado sprite chain in {source}")
            first_strip = max(roots, key=lambda i: int(sprites[i, 1] & 63))
            stop = next((i for i in range(first_strip + 1, 382) if not sprites[i, 1] & 64), 382)
            selected = sprites[first_strip:stop]
            selected[:, 3::2][selected[:, 4::2] >> 8 != 0x8e] = 0
            height = neo.native_height(int(selected[0, 0]), int(selected[0, 1] & 63))
            image = neo.render(raw, overscan=True, transparent=True,
                               native_chains=[(first_strip, stop, 0, 0, height)])
            bounds = image.getbbox()
            if not bounds:
                raise ValueError(f"Empty tornado sprite {source}")
            image = image.crop(bounds)
            image = image.resize((min(32, (image.width + 1) // 2), min(48, round(image.height * 120 / 224))),
                                 Image.Resampling.NEAREST)
            frame = Image.new("RGBA", (32, 48))
            frame.paste(image, ((32 - image.width) // 2, 48 - image.height))
            frames.append(np.array(frame))
    return frames


def graphics(directory, meta):
    from samsho4_match_assets import pack_matchups,memberships,pose_roles
    # Export logic and the enabled command set are part of the cache identity.
    # A retained capture must never silently restore pre-special combat banks.
    runtime_commands=repr((DIRECT,DIRECT_ALIASES,sorted(RISING),
                          [direct_capture_options(name) for name,_ in ROSTER])).encode()
    signature=hashlib.sha256(runtime_commands+b''.join((ROOT/'tools'/name).read_bytes() for name in
        ('samsho4_combat.py','samsho4_visuals.py','samsho4_recovery.py','samsho4_guard_break.py','samsho4_healing.py','samsho4_down_attack.py','samsho4_leaping.py','samsho4_combos.py','samsho4_unarmed.py','samsho4_weapons.py','samsho4_arts.py','samsho4_specials.py'))).hexdigest()[:16]
    flat_cache=directory/f'fighter-assets-{signature}-flat.pkl'
    (OUT/'graphics-source.json').write_text(json.dumps(dict(flat_cache=str(flat_cache)))+'\n')
    if flat_cache.exists():
        # Restore the matching combat headers too when building a fresh output.
        for name,data in pickle.loads(flat_cache.with_suffix('.metadata.pkl').read_bytes()).items():
            (OUT/name).write_bytes(data)
        flat,active,counts,body=pickle.loads(flat_cache.read_bytes())
        return pack_matchups(flat,active,counts,body,meta['sprite_offset'],directory,OUT)
    neo = NeoGeoGraphics(ROMS)
    stages = {}
    for name, capture_path in (("default", "stage/neo-2152.bin"), ("amakusa", "amakusa-stage/neo-14231.bin")):
        stage = np.array(neo.render(directory / capture_path).convert("RGB")
                         .resize((160, 120), Image.Resampling.NEAREST))
        stage = np.pad(stage, ((0, 8), (0, 0), (0, 0)), mode="reflect")
        stages[name] = np.pad(stage, ((0, 0), (0, 240), (0, 0)), mode="edge")
    exporter = Exporter(neo, ROMS)
    fighters = []
    combat_starts = []
    checkpoint=OUT/'fighter-export.checkpoint.pkl' if os.environ.get('SAMSHO4_EXPORT_CHECKPOINT')=='1' else None
    if checkpoint and checkpoint.exists():
        exporter,fighters,combat_starts=pickle.loads(checkpoint.read_bytes())
    for name, fighter in ROSTER[len(fighters):]:
        combat_starts.append(len(exporter.frames))
        fighters.append(exporter.fighter(directory / name, directory / "movement" / name,
                                         directory / "specials" / name, name, fighter, OUT, directory / "tornado",
                                         directory / "dash-attacks" / name))
        if checkpoint:
            checkpoint.write_bytes(pickle.dumps((exporter,fighters,combat_starts)))
            print('Exported',name,flush=True)
    assert all(len(poses)<16384 for poses in fighters), "A fighter exceeds the graphics cache ID range"
    combat = exporter.write(OUT)
    combat_starts = exporter.bank_starts
    tornado = tornado_art(neo, directory / "tornado")
    sample_tornado = np.concatenate([rgba[rgba[:, :, 3] != 0, :3] for rgba in tornado])
    sample = [np.tile(stage[:, :160].reshape(-1, 3), (16, 1)) for stage in stages.values()]
    for _, _, _, variants in (pose for fighter in fighters for pose in fighter):
        for rgba in variants:
            sample.append(rgba[rgba[:, :, 3] != 0, :3])

    sample.append(sample_tornado)
    strip = Image.fromarray(np.concatenate(sample)[None])
    quantized = strip.quantize(colors=14, method=Image.Quantize.MEDIANCUT)
    rgb = np.array(quantized.getpalette()[:42], dtype=np.uint8).reshape(-1, 3)
    colors = [0, 7, 255]
    colors.extend(int(c) for c in dict.fromkeys(dac(rgb)) if c not in colors)
    palette = np.array([0] + colors[:14] + [0] * max(0, 14 - len(colors)) + [0], dtype=np.uint16)
    if hasattr(exporter,'heal_fx'):palette[15]=56
    rgb = palette_rgb(palette).astype(np.int32)
    palette_bytes = palette.astype(np.uint8).tobytes()
    stage_data = {}
    for name, stage in stages.items():
        stage_indices = nearest(stage, rgb[1:15]) + 1
        dark = np.maximum(0, (stage.astype(np.int32) * 31 + 127) // 255 - 12) * 255 // 31
        stage_data[name] = packed(stage_indices) + packed(nearest(dark, rgb))
        preview = "stage" if name == "default" else f"stage-{name}"
        Image.fromarray(rgb[stage_indices[:, :160]].astype(np.uint8)).save(OUT / f"{preview}-preview.png")

    records = bytearray()
    fighter_rows = []
    fighter_banks = []
    heal_poses={p for row in getattr(exporter,'heal_fx',[]) for a,b,_,_ in row for p in (a,b) if p!=65535}
    pose_number=0
    for poses in fighters:
        rows = bytearray()
        banks = [bytearray(), bytearray()]
        locations = {}
        for (width, height), draw_x, draw_y, variants in poses:
            images = []
            for rgba in variants:
                indices = nearest(rgba[:, :, :3], rgb[1:15]) + 1
                indices[rgba[:, :, 3] == 0] = 0
                if pose_number in heal_poses:
                    from samsho4_healing import green_pixels
                    indices[green_pixels(rgba)]=15
                images.append(indices)
            pose_number+=1
            key = (width, height, *(packed(image) for image in images))
            if key not in locations:
                address, row_index = meta["sprite_offset"] + len(banks[0]), len(rows) // 16
                locations[key] = (address, row_index, 0)
                reverse = (width, height, *(packed(image[:, ::-1]) for image in images))
                if reverse != key:locations[reverse] = (address, row_index, 8)
                for i, indices in enumerate(images):
                    for facing in (indices, indices[:, ::-1]):
                        banks[i].extend(packed(facing))
                        if i == 0:
                            rows.extend(bounds(facing))
            address, row_index, storage_flip = locations[key]
            records += address.to_bytes(3, "little")
            records += struct.pack("<BBbbBHBBH", width, height, draw_x, draw_y, 1|storage_flip, 0, 128, 0, row_index)
        fighter_banks.append(banks)
        fighter_rows.append(rows)
    effects = bytearray()
    for rgba in tornado:
        indices = nearest(rgba[:, :, :3], rgb[1:15]) + 1
        indices[rgba[:, :, 3] == 0] = 0
        effects.extend(packed(indices))
        effects.extend(packed(indices[:, ::-1]))
    body_poses=pose_roles(exporter)
    flat=(palette_bytes,stage_data,records,fighter_rows,fighter_banks,combat,combat_starts,effects)
    counts=list(map(len,fighters));active=memberships(exporter,counts)
    flat_cache.write_bytes(pickle.dumps((flat,active,counts,body_poses)))
    metadata={path.name:path.read_bytes() for path in OUT.iterdir() if
        path.name=='samsho4_combat_data.h' or
        path.suffix=='.json' and any(part in path.name for part in ('reference','modifiers','impact-packing','combat-packing'))}
    flat_cache.with_suffix('.metadata.pkl').write_bytes(pickle.dumps(metadata))
    return pack_matchups(flat,active,counts,body_poses,meta['sprite_offset'],directory,OUT)


def replace_defines(file, **defines):
    path = OUT / file
    source = path.read_text()
    for key, value in defines.items():
        source, count = re.subn(rf"(?m)^#define {key} .*$", f"#define {key} {value}", source)
        if count != 1:
            raise ValueError(f"Missing or duplicate {key} in {path}")
    path.write_text(source)


def combat_effect_art(directory, palette):
    """Extract effect sprite columns from isolated MVS combat traces."""
    neo = NeoGeoGraphics(ROMS)
    rgb = palette_rgb(np.frombuffer(palette, dtype=np.uint8).astype(np.uint16))
    frames = (
        ((1,44,139,144), (1,46,139,143), (2,44,136,141), (2,46,136,140)),
        ((1,48,140,147), (1,52,140,148), (1,54,140,150), (1,56,140,151)),
        ((2,48,137,142), (2,50,137,142), (2,52,137,142), (2,54,137,141)),
    )
    result = bytearray()
    for sequence in frames:
        for case, tick, first, last in sequence:
            art = Image.new("RGBA", (32, 64))
            sprite = neo.render(directory / f"fx-{case}-{tick:02d}.bin", transparent=True,
                                strip_range=None if sequence is frames[1] else (first,last),
                                include_palettes={0x30} if sequence is frames[1] else None)
            if not sprite.getbbox():
                raise ValueError(f"Empty arcade effect in case {case}, field {tick}")
            sprite = sprite.crop(sprite.getbbox())
            sprite = sprite.resize((min(32, (sprite.width + 1) // 2),
                                    min(64, round(sprite.height * 15 / 28))), Image.Resampling.NEAREST)
            art.paste(sprite, ((32 - sprite.width) // 2, (64 - sprite.height) // 2))
            rgba = np.asarray(art)
            indices = np.where(rgba[:, :, 3], nearest(rgba[:, :, :3], rgb[1:15]) + 1, 0)
            result.extend(packed(indices))
            result.extend(packed(indices[:, ::-1]))
    return result


# Each row follows the corresponding English MVS matchup captures.
STAGE_ORDER = (
    (0,1,2,3,4,5,6,6,6), (2,3,4,5,6,6,6), (0,1,2,6,6,6),
    (0,3,4,5,6,6,6), (0,1,2,4,6,6,6), (0,2,3,4,5,6,6,6),
    (0,3,5,6,6,6), (2,4,5,6,6,6), (0,1,2,3,4,6,6,6),
    (0,2,5,6,6), (0,1,2,5,6,6,6), (0,1,2,4,6,6,6),
)
OPPONENT_STAGE = (0, 6, 5, 3, 4, 4, 0, 2, 3, 5, 1, 6, 6)


STAGE_WIDTH = 320
STAGE_CENTER = (STAGE_WIDTH - 160) // 2


def stage_layers(neo, path):
    """One arcade view in its two sprite layers, overscan RGBA: the far chain
    (rooted below strip 31: sky, moon, distant castle), which scrolls at half
    the camera's speed, and the near chain in front of it; plus the backdrop."""
    raw = np.fromfile(path, dtype="<u2")
    strips = raw[4096:].reshape(382, 67)
    roots = [i for i in range(111) if not strips[i, 1] & 64 and strips[i, 1] & 63]
    if sorted(i < 31 for i in roots) != [False, True]:
        raise ValueError(f"Unexpected stage sprite chains in {path}")
    def render(keep, transparent=True):
        copy = raw.copy()
        chains = copy[4096:].reshape(382, 67)
        for i in roots:
            if (i < 31) not in keep:
                chains[i, 1] &= ~63
        return np.asarray(neo.render(copy, overscan=True, transparent=transparent), dtype=np.int16)
    far, near = render((True,)), render((False,))
    backdrop = render((), transparent=False)[..., :3]
    whole = np.asarray(neo.render(raw, overscan=True).convert("RGB"), dtype=np.int16)
    layered = np.where(near[..., 3:] > 0, near[..., :3], np.where(far[..., 3:] > 0, far[..., :3], backdrop))
    if np.any(layered != whole):
        raise ValueError(f"Stage layers do not rebuild the arcade view in {path}")
    return far, near, backdrop


def stitch_views(views, step, check, name):
    """Joins views each `step` arcade pixels right of the one before, at the
    best matching columns with a short feather. Opaque pixels must agree."""
    image = views[0]
    overlap, feather = views[0].shape[1] - step, 12
    for view in views[1:]:
        left, right = image[:, -overlap:], view[:, :overlap]
        differences = np.abs(left - right)[..., :3]
        shared = (left[..., 3] > 0) & (right[..., 3] > 0) if left.shape[2] == 4 else np.ones(left.shape[:2], bool)
        shared[:check.start] = shared[check.stop:] = False
        if shared.any() and differences[shared].mean() > 8:
            raise ValueError(f"Arcade panorama overlap is misaligned: {name}")
        delta = differences.mean(axis=(0, 2))
        seam = min(range(40, overlap - 39), key=lambda x: delta[x - feather:x + feather].sum())
        weight = np.clip((np.arange(overlap) - seam + feather) / (2 * feather), 0, 1)
        blend = np.rint(left * (1 - weight[None, :, None]) +
                        right * weight[None, :, None]).astype(np.int16)
        image = np.concatenate((image[:, :-overlap], blend, view[:, overlap:]), axis=1)
    return image


def stitch_stage(neo, panoramas, stage, above=0):
    """The stage panorama from three arcade views 160 pixels apart. Each
    layer is joined at its own scroll: the near one moves 160 pixels between
    views, the far one 80, so joining them together doubled the far castle
    and moon. above: arcade rows above the screen to include (at most 160)."""
    views = [stage_layers(neo, panoramas / str(center) / f"pan-{stage:02d}.bin")
             for center in (80, 320, 560)]
    rows, columns = slice(160 - above, 160 + 224), slice(96, 416)
    near = stitch_views([v[1][rows, columns] for v in views], 160, slice(above + 112, above + 200),
                        f"stage {stage} near layer")
    far = stitch_views([v[0][rows, columns] for v in views], 80, slice(0, above + 224),
                       f"stage {stage} far layer")
    backdrop = views[1][2][rows, columns][:, :1]
    far = np.where(far[..., 3:] >= 128, far[..., :3], backdrop)
    # The far layer as the middle camera shows it behind the near one. Its
    # pixels never seen there are mirrored in at the edges.
    behind = np.pad(far, ((0, 0), (80, 80), (0, 0)), mode="reflect")
    return Image.fromarray(np.where(near[..., 3:] >= 128, near[..., :3], behind).astype(np.uint8))


def stage_colors(pixels, rgb):
    """The shared colors 1-14 plus the Uzebox color that best completes them
    for this stage (least squared error over its pixels): (colors, byte)."""
    every = palette_rgb(np.arange(256, dtype=np.uint16))
    sample = np.asarray(pixels, dtype=np.int32).reshape(-1, 3)[::7]
    shared = ((sample[:, None, :] - rgb[1:15][None]) ** 2).sum(-1).min(1)
    errors = [np.minimum(shared, ((sample - every[c]) ** 2).sum(-1)).sum() for c in range(256)]
    extra = int(np.argmin(errors))
    return np.concatenate((rgb[1:15], every[extra][None])), extra


def stage_graphics(directory, panoramas, palette):
    neo = NeoGeoGraphics(ROMS)
    rgb = palette_rgb(np.frombuffer(palette, dtype=np.uint8).astype(np.uint16))
    images = []
    stages = {}
    def pixels(image):
        image = image.resize((STAGE_WIDTH, 120), Image.Resampling.NEAREST)
        image = np.pad(np.asarray(image.convert("RGB")), ((0, 8), (0, 0), (0, 0)), mode="reflect")
        return np.pad(image, ((0, 0), (0, 400 - STAGE_WIDTH), (0, 0)), mode="edge")

    above = round(STAGE_HEADROOM * 224 / 120)
    for stage in range(7):
        # The rows above the resting view, at the same scale, are stored first.
        tall = stitch_stage(neo, panoramas, stage + 1, above)
        raw = tall.crop((0, above, tall.width, tall.height))
        images.append(raw)
        image = pixels(raw)
        sky = np.asarray(tall.crop((0, 0, tall.width, above))
                         .resize((STAGE_WIDTH, STAGE_HEADROOM), Image.Resampling.NEAREST))
        sky = np.pad(sky, ((0, 0), (0, 400 - STAGE_WIDTH), (0, 0)), mode="edge")
        dark = (image.astype(np.uint16) * 3 // 5).astype(np.uint8)
        # Color 0 never shows in a battle (sprites treat it as transparent), so
        # each stage gets its own: the one that best completes the shared colors.
        colors, extra = stage_colors(np.concatenate((sky, image))[:, :STAGE_WIDTH], rgb)
        def quantized(pixels):
            found = nearest(pixels, colors)
            return np.where(found == 14, 0, found + 1).astype(np.uint8)
        indices, sky = quantized(image), quantized(sky)
        battle_palette = bytes(palette[:16])
        battle_palette = bytes((extra,)) + battle_palette[1:]
        stages[stage] = battle_palette + packed(sky) + packed(indices) + packed(nearest(dark, rgb))
        shown = np.concatenate((colors[14:15], rgb[1:15]))
        Image.fromarray(shown[np.concatenate((sky, indices))[:, :STAGE_WIDTH]].astype(np.uint8)).save(OUT / f"arcade-stage-{stage}.png")

    scenes = []
    for (fighter, _), order in zip(ROSTER[:STORY_COUNT], STAGE_ORDER):
        speeches = original_text(fighter, "battle")
        if len(speeches) != len(order):
            raise ValueError(f"Missing arcade matchup text for {fighter}")
        for battle, stage in enumerate(order, 1):
            scene = Image.fromarray(pixels(images[stage]))
            bubble = speech_panel(speeches[battle - 1]["text"])
            scene.paste(bubble, (STAGE_CENTER, 16), bubble)
            scenes.append((stage, packed(nearest(np.asarray(scene), rgb[1:15]) + 1)))
    return stages, scenes


def round_banners(directory, palette):
    neo = NeoGeoGraphics(ROMS)
    rgb = palette_rgb(np.frombuffer(palette, dtype=np.uint8).astype(np.uint16))
    ink = np.array([1, 2, 8, 3], dtype=np.uint8)
    banners = []
    for name, frame, strips in (
        ("fair-and-square", 1881, (267, 275)),
        ("battle-1", 1950, (142, 150)),
        ("battle-2", 2340, (267, 275)),
        ("battle-3", 3024, (143, 151)),
        ("engarde", 2010, (142, 150)),
    ):
        image = neo.render(directory / f"neo-{frame:04d}.bin", transparent=True, strip_range=strips)
        image = image.crop((64, 64, 256, 160)).resize((96, 48), Image.Resampling.NEAREST)
        rgba = np.array(image)
        indices = np.where(rgba[:, :, 3], ink[nearest(rgba[:, :, :3], rgb[ink])], 0)
        if not np.count_nonzero(indices):
            raise ValueError(f"Missing arcade banner {name}")
        Image.fromarray(rgb[indices].astype(np.uint8)).save(OUT / f"round-{name}-preview.png")
        banners.append(packed(indices))
    return b"".join(banners)


def ending_nibbles(times):
    """Each ending page shows for max(180, 120+22*words) fields. Pack words-2
    (0 for short pages) in nibbles; 15 stands for the one 30-word page."""
    codes = []
    for t in times:
        n = max(2, (t - 120) // 22) - 2
        assert t == max(180, 164 + 22 * n), t
        assert n < 15 or n == 28, t
        codes.append(15 if n == 28 else n)
    codes.append(0)
    return [codes[i] | codes[i + 1] << 4 for i in range(0, len(codes) - 1, 2)]




def archive(directory, meta):
    original = (BASE / "WALK.DAT").read_bytes()
    if len(original) != meta["archive_bytes"]:
        raise ValueError("SFA2 archive length does not match the exported layout")
    exported=graphics(directory,meta)
    palette, _, records, fighter_rows, fighter_banks, combat, combat_starts, effects = exported[:8]
    match_assets,pose_starts=exported[8:]
    effects += combat_effect_art(directory / "effects", palette)
    stage, scenes = stage_graphics(directory / "dialogue", directory / "panoramas", palette)
    bank_capacity = max(len(entry[0][0]) for entry in match_assets)
    graphics_stride = (bank_capacity + 15) & ~15
    pair_sizes=[((len(match_assets[a*len(ROSTER)+b][0][0])+15)&~15)+len(match_assets[b*len(ROSTER)+a][0][1 if a==b else 0]) for a in range(len(ROSTER)) for b in range(len(ROSTER))]
    pair_capacity=max(pair_sizes)
    graphics_end = meta["sprite_offset"] + pair_capacity
    # Zankuro has no portrait on the MVS select screen. Use his arcade idle sprite.
    boss = directory / "zankuro"
    idle = long(clip(trace(boss)[1], 1, {0}, 66)[0], 0x4e)
    neo = NeoGeoGraphics(ROMS)
    poses = (draw_pose(neo, path, 1, np.fromfile(path, dtype="<u2", count=4096))
             for path in sorted(boss.glob(f"1-{idle:08x}-*.bin")))
    zankuro = Image.fromarray(next(pose[3][0] for pose in poses if pose))
    frontend, story = encode(directory / "stage", directory / "dialogue", zankuro, OUT,
                             dac, palette_rgb, nearest, packed)
    idle_poses = []
    for name, _ in ROSTER:
        capture_dir = directory / name
        fields = clean_cycle(clip(trace(capture_dir)[1], 1, {0}, 66))
        idle = []
        for frame in range(DUEL_FRAMES):
            pointer = long(fields[frame * len(fields) // DUEL_FRAMES], 0x4e)
            paths = sorted(capture_dir.glob(f"1-{pointer:08x}-*.bin"))
            poses = (draw_pose(neo, path, 1, np.fromfile(path, dtype="<u2", count=4096))
                     for path in paths)
            idle.append(max((pose for pose in poses if pose),
                            key=lambda pose: np.count_nonzero(pose[3][0][:, :, 3])))
        idle_poses.append(idle)
    duel_bg, duel_atlas = versus(directory / "stage", zankuro, idle_poses, OUT,
                                dac, palette_rgb, nearest, packed)
    if len(duel_atlas) > graphics_stride:
        raise ValueError("Versus previews exceed the first fighter's SPI bank")
    story_slot = (graphics_end + 15) & ~15
    banner_slot = story_slot + 25600
    banners = round_banners(directory / "rounds", palette)
    menu_slot = meta["sprite_offset"]+((len(duel_atlas)+15)&~15)
    assert menu_slot+len(frontend)<=graphics_end
    frame_table = (banner_slot + len(banners) + 3) & ~3
    descriptor_stride=(max(len(entry[2]) for entry in match_assets)+3)&~3
    descriptor_capacity=2*descriptor_stride
    effect_slot = frame_table + descriptor_capacity
    replace_defines("frontend_assets.h", BANNER_OFFSET=f"{banner_slot}UL")
    replace_defines("frames.inc", FRAME_TABLE_OFFSET=f"{frame_table}UL")
    bounds_stride = max(max(len(entry[1]),len(entry[5]) if len(entry)>5 else 0) for entry in match_assets)
    combat_ends = combat_starts[1:] + [len(combat)]
    combat_stride = (max(end - start for start, end in zip(combat_starts, combat_ends)) + 3) & ~3
    data = bytearray()

    def append(blob):
        offset = len(data)
        data.extend(blob)
        return offset

    # Retain SPI destination addresses used by the assembler and game tables.
    plan = [(0, 0, 0)] * len(meta["boot_plan"])
    plan[1] = (append(palette), 0, len(palette))
    sound, sound_count = export_sound(directory, ROSTER, ROMS, SOUND_SLOT, OUT)
    reference = json.loads((OUT / "sound-reference.json").read_text())
    from samsho4_cpu_recovery import generate as generate_cpu_recovery
    from samsho4_metadata import pack as pack_metadata
    generate_cpu_recovery(OUT)
    # The CPU's special moves are measured by playing them; see samsho4_cpu.py.
    from samsho4_cpu import measure as measure_cpu
    measure_cpu(OUT); generate_cpu_recovery(OUT)
    # Hit reactions across different fighters are measured the same way.
    from samsho4_reactions import measure as measure_reactions
    measure_reactions(OUT)
    metadata=pack_metadata(OUT)

    execution_sound=reference['common']['NO_CONTEST0']
    execution_payload=(OUT/'no-contest-sound.bin').read_bytes()
    common_ids=set(reference['common'].values())-{0,execution_sound,execution_sound+1,reference['common']['ACTION_CAST0'],reference['common']['ACTION_HIT0']}
    system_payload=(OUT/'system-sound.bin').read_bytes()
    guard_payload=(OUT/'guard-sound.bin').read_bytes()
    down_payload=(OUT/'down-sound.bin').read_bytes()
    leap_payload=(OUT/'leap-sound.bin').read_bytes()
    extended_effects=reference.get('extended_effects')
    extended_payload=(OUT/'extended-sound.bin').read_bytes() if extended_effects else b''

    def sound_bank(fighters=(),tail_slot=0,holes=(),filled=None):
        needed = set(common_ids)
        def collect(value):
            if isinstance(value, list):
                for entry in value: collect(entry)
            elif value: needed.add(value)
        for fighter in fighters:
            name = ROSTER[fighter][0]
            for key in ("swing", "hit", "guard"):
                collect(reference["fighters"][name][key])
            for key in ("defeat", "final_defeat"):
                collect(reference["finish"][key][fighter])
            collect([event[1] for event in reference["victory_events"][fighter]])
            collect([event[1] for event in reference["victory_events"][fighter+len(ROSTER)]])
            from samsho4_special_commands import DIRECT
            first=sum(len(DIRECT.get(n,())) for n,_ in ROSTER[:fighter])
            for index in range(first,first+len(DIRECT.get(name,()))):
                if index>=reference['special_sound_base']:
                    collect(reference['special_sfx'][index-reference['special_sound_base']])
        custom={}
        if fighters:
            for lane,(attacker,defender) in enumerate((fighters,fighters[::-1])):
                entry=reference['executions'][attacker][defender]
                if entry:
                    custom[execution_sound+lane]=execution_payload[entry['offset']:entry['offset']+entry['bytes']]
                    needed.add(execution_sound+lane)
        def clip_data(index):
            if index in custom:return custom[index]
            address,pairs=struct.unpack_from('<IH',sound,index*8)
            return sound[address-SOUND_SLOT:address-SOUND_SLOT+pairs*2]
        descriptors=bytearray(sound_count*8+(2048 if extended_effects else 2*4*7*8+16+96+64+32));payload=bytearray();tail=bytearray();locations={};spare=[bytearray() for _ in holes]
        def place(clip):
            if clip not in locations:
                if SOUND_SLOT+len(descriptors)+len(payload)+len(clip)<=SOUND_LIMIT:
                    destination=SOUND_SLOT+len(descriptors)+len(payload);payload.extend(clip)
                else:
                    for (hole,size),blob in zip(holes,spare):
                        if len(blob)+len(clip)<=size:
                            destination=hole+len(blob);blob.extend(clip);break
                    else:destination=tail_slot+len(tail);tail.extend(clip)
                locations[clip]=destination
            return locations[clip]
        order=sorted(common_ids)+sorted(needed-common_ids,key=lambda i:(-len(clip_data(i)),i))
        for index in order:
            clip=clip_data(index)
            if not clip or len(clip)%2:raise ValueError(f'Missing matchup sound: {index}')
            struct.pack_into('<IHBB',descriptors,index*8,place(clip),len(clip)//2,*clip[:2])
        for lane in range(2):
            first=(execution_sound+lane)*8
            backup=sound_count*8+(lane*1024+32*8 if extended_effects else 448+lane*8)
            descriptors[backup:backup+8]=descriptors[first:first+8]
        for lane,fighter in enumerate(fighters):
            for kind,entry in enumerate(reference['system_effects'][ROSTER[fighter][0]]):
                for phase,cue in enumerate(entry['clips']):
                    if not cue:continue
                    clip=system_payload[cue['offset']:cue['offset']+cue['bytes']]
                    struct.pack_into('<IHBB',descriptors,sound_count*8+((lane*128+kind*8+phase) if extended_effects else (lane*28+kind*7+phase))*8,place(clip),len(clip)//2,*clip[:2])
        for lane,fighter in enumerate(fighters):
            for column,cue in enumerate(reference['guard_effects'][ROSTER[fighter][0]]):
                if not cue:continue
                kind=0 if column==4 else column if column<2 else 2
                phase=1 if column==4 else 0 if column<2 else column-2
                clip=guard_payload[cue['offset']:cue['offset']+cue['bytes']]
                struct.pack_into('<IHBB',descriptors,sound_count*8+((lane*128+(kind+5)*8+phase)*8 if extended_effects else 464+(lane*6+kind*2+phase)*8),place(clip),len(clip)//2,*clip[:2])
        for lane,fighter in enumerate(fighters):
            for phase,cue in enumerate(reference['down_effects'][ROSTER[fighter][0]]):
                if cue:
                    clip=down_payload[cue['offset']:cue['offset']+cue['bytes']]
                    struct.pack_into('<IHBB',descriptors,sound_count*8+((lane*128+64+phase)*8 if extended_effects else 560+(lane*4+phase)*8),place(clip),len(clip)//2,*clip[:2])
        for lane,fighter in enumerate(fighters):
            for phase,cue in enumerate(reference['leap_effects'][ROSTER[fighter][0]]):
                if cue:
                    clip=leap_payload[cue['offset']:cue['offset']+cue['bytes']]
                    struct.pack_into('<IHBB',descriptors,sound_count*8+((lane*128+72+phase)*8 if extended_effects else 624+(lane*2+phase)*8),place(clip),len(clip)//2,*clip[:2])
        if extended_effects:
            for lane,fighter in enumerate(fighters):
                for request,cue in extended_effects[ROSTER[fighter][0]].items():
                    clip=extended_payload[cue['offset']:cue['offset']+cue['bytes']]
                    struct.pack_into('<IHBB',descriptors,sound_count*8+(lane*128+int(request))*8,place(clip),len(clip)//2,*clip[:2])
        if filled is not None:filled.extend((hole,blob) for (hole,_),blob in zip(holes,spare) if blob)
        result=descriptors+payload
        if tail:
            result.extend(bytes(SOUND_LIMIT-SOUND_SLOT-len(result)));result.extend(tail)
        return result

    # A matchup's clips come from shared segments, each stored once in the
    # archive: the common clips, each fighter's own clips, and the pair's
    # No Contest clips. A segment is copied whole, in pieces split at clip
    # boundaries where the main sound area fills up; the descriptors point
    # every request at its clip's first copy. Clip bytes are unchanged.
    def fighter_ids(fighter):
        needed=set()
        def collect(value):
            if isinstance(value, list):
                for entry in value: collect(entry)
            elif value: needed.add(value)
        name = ROSTER[fighter][0]
        for key in ("swing", "hit", "guard"):
            collect(reference["fighters"][name][key])
        for key in ("defeat", "final_defeat"):
            collect(reference["finish"][key][fighter])
        collect([event[1] for event in reference["victory_events"][fighter]])
        collect([event[1] for event in reference["victory_events"][fighter+len(ROSTER)]])
        from samsho4_special_commands import DIRECT
        first=sum(len(DIRECT.get(n,())) for n,_ in ROSTER[:fighter])
        for index in range(first,first+len(DIRECT.get(name,()))):
            if index>=reference['special_sound_base']:
                collect(reference['special_sfx'][index-reference['special_sound_base']])
        return needed-common_ids
    def stored_clip(index):
        address,pairs=struct.unpack_from('<IH',sound,index*8)
        clip=sound[address-SOUND_SLOT:address-SOUND_SLOT+pairs*2]
        if not clip or len(clip)%2:raise ValueError(f'Missing matchup sound: {index}')
        return clip
    def lane_effects(fighter):
        """(descriptor index within the lane's 128 extended requests, clip) of a fighter's own cues."""
        name=ROSTER[fighter][0];result=[]
        for kind,entry in enumerate(reference['system_effects'][name]):
            for phase,cue in enumerate(entry['clips']):
                if cue:result.append((kind*8+phase,system_payload[cue['offset']:cue['offset']+cue['bytes']]))
        for column,cue in enumerate(reference['guard_effects'][name]):
            if not cue:continue
            kind=0 if column==4 else column if column<2 else 2
            phase=1 if column==4 else 0 if column<2 else column-2
            result.append(((kind+5)*8+phase,guard_payload[cue['offset']:cue['offset']+cue['bytes']]))
        for phase,cue in enumerate(reference['down_effects'][name]):
            if cue:result.append((64+phase,down_payload[cue['offset']:cue['offset']+cue['bytes']]))
        for phase,cue in enumerate(reference['leap_effects'][name]):
            if cue:result.append((72+phase,leap_payload[cue['offset']:cue['offset']+cue['bytes']]))
        for request,cue in extended_effects[name].items():
            result.append((int(request),extended_payload[cue['offset']:cue['offset']+cue['bytes']]))
        return result
    def unique(clips,exclude=()):
        seen=set(exclude);result=[]
        for clip in clips:
            clip=bytes(clip)
            if clip not in seen:seen.add(clip);result.append(clip)
        return result
    common_segment=unique(stored_clip(i) for i in sorted(common_ids))
    fighter_segments=[unique([stored_clip(i) for i in sorted(fighter_ids(f),key=lambda i:(-len(stored_clip(i)),i))]+
                             [clip for _,clip in lane_effects(f)],common_segment) for f in range(len(ROSTER))]
    descriptor_bytes=sound_count*8+2048
    def pair_sound(fighters,tail_slot):
        """Return (descriptors, pieces, primary bytes used, tail bytes) of a matchup's sound.

        A piece is (segment clips, first clip, clip count, SPI destination)."""
        a,b=fighters
        custom={}
        for lane,(attacker,defender) in enumerate((fighters,fighters[::-1])):
            entry=reference['executions'][attacker][defender]
            if entry:custom[execution_sound+lane]=bytes(execution_payload[entry['offset']:entry['offset']+entry['bytes']])
        segments=[common_segment,fighter_segments[a]]+([fighter_segments[b]] if b!=a else [])
        placed=set(clip for segment in segments for clip in segment)
        own=unique(custom.values(),placed)
        if own:segments.append(own)
        regions=[[SOUND_SLOT+descriptor_bytes,SOUND_LIMIT],[tail_slot,None]]
        region=0;pieces=[];locations={}
        for segment in segments:
            start=0
            for n,clip in enumerate(segment):
                cursor,limit=regions[region]
                if limit is not None and cursor+len(clip)>limit:
                    if n>start:pieces.append((segment,start,n-start,piece_at))
                    region+=1;start=n;cursor=regions[region][0]
                if n==start:piece_at=cursor
                locations.setdefault(clip,cursor);regions[region][0]=cursor+len(clip)
            if len(segment)>start:pieces.append((segment,start,len(segment)-start,piece_at))
        def clip_of(index):return custom[index] if index in custom else bytes(stored_clip(index))
        descriptors=bytearray(descriptor_bytes)
        ids=set(common_ids)|fighter_ids(a)|fighter_ids(b)|set(custom)
        for index in ids:
            clip=clip_of(index)
            struct.pack_into('<IHBB',descriptors,index*8,locations[clip],len(clip)//2,*clip[:2])
        for lane in range(2):
            first=(execution_sound+lane)*8;backup=sound_count*8+lane*1024+32*8
            descriptors[backup:backup+8]=descriptors[first:first+8]
        for lane,fighter in enumerate(fighters):
            for request,clip in lane_effects(fighter):
                clip=bytes(clip)
                struct.pack_into('<IHBB',descriptors,sound_count*8+(lane*128+request)*8,locations[clip],len(clip)//2,*clip[:2])
        primary=regions[0][0]-SOUND_SLOT
        return descriptors,pieces,primary,regions[1][0]-tail_slot

    boot_sound = sound_bank()
    plan[4] = (append(boot_sound), SOUND_SLOT, len(boot_sound))
    replace_defines("audio_assets.h", AUDIO_DESCRIPTOR_OFFSET=f"{SOUND_SLOT}UL", AUDIO_SFX_COUNT=sound_count)
    sound_end = (SOUND_SLOT + len(boot_sound) + 3) & ~3
    # Sound tails and fighter art have different worst-case matchups. Put
    # each tail directly after that pair's actual art, rather than reserving
    # both independent maxima. All locations remain static in the copy plan.
    # The metadata slots are sized for the largest fighter. What this pair
    # leaves unused at their ends holds sound clips as well.
    def pair_holes(a,b,bounds_at=0,combat_at=0):
        result=[]
        for slot,(fighter,opponent) in enumerate(((a,b),(b,a))):
            variant=match_assets[fighter*len(ROSTER)+opponent]
            rows=variant[5] if slot and a==b and len(variant)>5 else variant[1]
            for base,stride,used in ((bounds_at,bounds_stride,len(rows)),(combat_at,combat_stride,combat_ends[fighter]-combat_starts[fighter])):
                used=(used+3)&~3
                if stride-used>=512:result.append((base+slot*stride+used,stride-used))
        return result
    preliminary=[pair_sound((a,b),0) for a in range(len(ROSTER)) for b in range(len(ROSTER))]
    tail_sizes=[entry[3] for entry in preliminary]
    tail_slots=[(meta['sprite_offset']+size+15)&~15 for size in pair_sizes]
    fight_end=max(base+size for base,size in zip(tail_slots,tail_sizes))
    crowded=sorted(range(len(pair_sizes)),key=lambda n:-tail_slots[n]-tail_sizes[n])[:12]
    print('Largest matchups',[(ROSTER[n//len(ROSTER)][0],ROSTER[n%len(ROSTER)][0],pair_sizes[n],tail_sizes[n]) for n in crowded],flush=True)
    (OUT/'matchup-memory.json').write_text(json.dumps(dict(art=pair_sizes,sound_tail=tail_sizes))+'\n')
    story_slot=(fight_end+15)&~15
    banner_slot=story_slot+25600
    frame_table=(banner_slot+len(banners)+3)&~3
    effect_slot=frame_table+descriptor_capacity
    bounds_slot=(effect_slot+len(effects)+3)&~3
    combat_offset=bounds_slot+2*bounds_stride
    # The inherited SFA2 dark-stage copy is unreachable in this Slash runtime.
    # Keep the source image in the archive; reserve no duplicate live bitmap.
    super_bg_slot=16
    sound_tail_slot=min(tail_slots)
    sound_banks=[pair_sound((a,b),tail_slots[a*len(ROSTER)+b]) for a in range(len(ROSTER)) for b in range(len(ROSTER))]
    assert [entry[2:] for entry in sound_banks]==[entry[2:] for entry in preliminary]
    # Bytes from SOUND_SLOT a matchup's sound reaches in the main area, as one bank would.
    sound_extents=[(SOUND_LIMIT-SOUND_SLOT if tail else used) for _,_,used,tail in sound_banks]
    sound_tail_bytes=max(tail_sizes)
    metadata_slot=(combat_offset+2*combat_stride+3)&~3
    menu_music_slot=(metadata_slot+len(metadata)+255)&~255
    replace_defines('frontend_assets.h',BANNER_OFFSET=f'{banner_slot}UL')
    replace_defines('frames.inc',FRAME_TABLE_OFFSET=f'{frame_table}UL')
    # Menu and battle tracks share SPI space. Only one set plays at a time.
    battle_music_slot = menu_music_slot
    print('Match layout',dict(graphics=pair_capacity,graphics_end=graphics_end,table=len(records),bounds=bounds_stride,combat=combat_stride,sound_tail=sound_tail_slot,sound_extra=sound_tail_bytes,music=menu_music_slot,sound=SOUND_SLOT),flush=True)
    if battle_music_slot >= HEADROOM_SLOT - 16:
        raise ValueError("Matchup data overlaps the sound bank")
    (OUT / "samsho4_combat_offset.h").write_text(
        f"#define SS4_DIRECTORY_BYTES 4\n"
        f"#define SS4_BOX_POOL_OFFSET {json.loads((OUT/'combat-packing-checks.json').read_text())['banks'][0]['box_pool_offset']}\n"
        f"#define SS4_METADATA_OFFSET {metadata_slot}UL\n"
        f"#define SS4_COMBAT_OFFSET {combat_offset}UL\n"
        f"#define SS4_DESCRIPTOR_BYTES {descriptor_stride}UL\n"
        '#define SS4_POSE_BASES {'+','.join(map(str,pose_starts))+'}\n'
        f"#define SS4_COMBAT_STRIDE {combat_stride}UL\n"
        "#define SS4_COMBAT_STARTS {" + ",".join(f"{start}UL" for start in combat_starts) + "}\n"
        f"#define SS4_BOUNDS_STRIDE {bounds_stride}UL\n")
    segments, tracks, stage_banks, menu_banks = export_music(
        directory / "music", ROSTER, battle_music_slot, HEADROOM_SLOT - 16,
        ((MUSIC_GAP, 0x3e0000 - MUSIC_GAP), (BATTLE_MUSIC_TAIL, 0x400000 - BATTLE_MUSIC_TAIL)),
        ((sound_end, SOUND_LIMIT - sound_end),), OUT)
    plan = plan[:5]
    plan.extend(((append(bytes(descriptor_capacity)), frame_table, descriptor_capacity), (append(effects), effect_slot, len(effects))))
    plan.append((append(metadata),metadata_slot,len(metadata)))
    menu_boot_index = len(plan)
    plan.append((append(frontend), menu_slot, len(frontend)))
    plan.append((append(banners), banner_slot, len(banners)))
    menu_preview_index = len(plan)
    plan.append((append(duel_bg), story_slot, len(duel_bg)))
    plan.append((append(duel_atlas), meta["sprite_offset"], len(duel_atlas)))
    for address, bank in menu_banks:
        plan.append((append(bank), address, len(bank)))
    story_offset = append(story)
    # A stage's offset names its resting view; its headroom rows come just before.
    stage_offsets = {name: append(bank) + 16 + HEADROOM_BYTES for name, bank in stage.items()}
    # Several story battles share a scene (same stage and speech): store each once.
    scene_offsets = {}
    def scene_source(art):
        if bytes(art) not in scene_offsets:scene_offsets[bytes(art)] = append(art)
        return scene_offsets[bytes(art)]
    scene_directory = b"".join(struct.pack("<II", stage_offsets[stage], scene_source(art))
                               for stage, art in scenes)
    sound_sources={}
    def sound_source(bank):
        key=bytes(bank)
        if key not in sound_sources:sound_sources[key]=append(bank)
        return sound_sources[key]
    sound_directory=bytearray()
    # Each fighter's pose descriptors for one opponent start like those for
    # another: keep as baseline the one sharing the longest prefixes.
    PARTIAL_PREFIX=4096
    descriptor_baselines=[]
    for fighter in range(len(ROSTER)):
        blobs=[bytes(match_assets[fighter*len(ROSTER)+o][2]) for o in range(len(ROSTER))]+[bytes(match_assets[fighter*len(ROSTER)+fighter][4])]
        descriptor_baselines.append(max(blobs,key=lambda base:sum(len(os.path.commonprefix([b,base])) for b in blobs)))
    match_plan_stride=4+24*12
    match_plan_source=append(bytes(len(ROSTER)**2*match_plan_stride))
    shared_prefixes=[]
    for a in range(len(ROSTER)):
        for b in range(len(ROSTER)):
            copies=[]
            pair_stride=(len(match_assets[a*len(ROSTER)+b][0][0])+15)&~15
            def chunks(blob,baseline,destination,partial=False):
                blob=bytes(blob);baseline=bytes(baseline)
                prefix=len(baseline) if blob.startswith(baseline) else 0
                if partial and not prefix:
                    # Any common prefix long enough to pay for its copy entry.
                    prefix=len(os.path.commonprefix([blob,baseline]))
                    if prefix<PARTIAL_PREFIX:prefix=0
                shared_prefixes.append(prefix)
                if prefix:copies.append((sound_source(baseline),destination,prefix))
                if prefix<len(blob):copies.append((sound_source(blob[prefix:]),destination+prefix,len(blob)-prefix))
            for slot,(fighter,opponent) in enumerate(((a,b),(b,a))):
                variant=match_assets[fighter*len(ROSTER)+opponent]
                costume=1 if slot and a==b else 0
                chunks(variant[0][costume],fighter_banks[fighter][costume],meta['sprite_offset']+slot*pair_stride)
                rows=variant[5] if costume and len(variant)>5 else variant[1]
                chunks(rows,fighter_rows[fighter],bounds_slot+slot*bounds_stride,partial=True)
                start,end=combat_starts[fighter],combat_ends[fighter]
                copies.append((sound_source(combat[start:end]),combat_offset+slot*combat_stride,end-start))
                descriptors=variant[4] if costume else variant[2]
                chunks(descriptors,descriptor_baselines[fighter],frame_table+slot*descriptor_stride,partial=True)
            copies.append((sound_source(metadata),metadata_slot,len(metadata)))
            descriptors,pieces,_,_=sound_banks[a*len(ROSTER)+b]
            copies.append((sound_source(descriptors),SOUND_SLOT,len(descriptors)))
            for segment,first,count,destination in pieces:
                source=sound_source(b''.join(segment))+sum(map(len,segment[:first]))
                copies.append((source,destination,sum(map(len,segment[first:first+count]))))
            copies.sort(key=lambda copy:copy[0])
            encoded=struct.pack('<I',pair_stride)+b''.join(struct.pack('<III',*copy) for copy in copies)
            assert len(encoded)<=match_plan_stride
            source=match_plan_source+(a*len(ROSTER)+b)*match_plan_stride
            data[source:source+len(encoded)]=encoded
            sound_directory.extend(struct.pack('<II',source,len(copies)))
    (OUT/'matchup-assets-checks.json').write_text(json.dumps(dict(passed=True,matchups=len(ROSTER)**2,maximum_graphics_bytes=bank_capacity,shared_prefix_bytes=sum(shared_prefixes),all_assets_preloaded=True),indent=2)+'\n')
    scene_slot = SOUND_LIMIT + meta["boot_plan_delta"] + 12 * len(plan) + 16 * len(ROSTER)
    story_counts = [len(list((directory / "dialogue" / name).glob("battle-*.png"))) for name, _ in ROSTER[:STORY_COUNT]]
    ending_counts = [len(original_text(name, "ending")) for name, _ in ROSTER[:STORY_COUNT]]
    ending_times = [max(180, 120 + len(entry["text"].split()) * 22) if entry["text"] else 180
                    for name, _ in ROSTER[:STORY_COUNT] for entry in original_text(name, "ending")]
    if sum(ending_counts) > 256:
        raise ValueError("Ending page numbers no longer fit the byte tables")

    if max(ending_counts) * 25600 > graphics_stride:
        raise ValueError("The complete ending exceeds the first fighter's SPI bank")
    page_count = sum(story_counts) + sum(ending_counts)
    if (story_counts != list(map(len, STAGE_ORDER)) or not all(ending_counts)
            or len(story) != sum(ending_counts) * 25600):
        raise ValueError("Missing original arcade dialogue pages")
    story_pages = [sum(story_counts[:i]) for i in range(STORY_COUNT)]
    ending_pages = [sum(ending_counts[:i]) for i in range(STORY_COUNT)]
    if sum(story_counts) > 255 or page_count > 65535 or any(count > 255 for count in ending_counts):
        raise ValueError("Arcade dialogue exceeds the page index range")
    (OUT / "samsho4_frontend.h").write_text(
        f"#define SS4_MENU_BOOT_INDEX {menu_boot_index}\n"
        f"#define SS4_MENU_PREVIEW_INDEX {menu_preview_index}\n"
        f"#define SS4_EFFECT_SLOT {effect_slot}\n"
        f"#define SS4_FIGHTER_COUNT {len(ROSTER)}\n"
        f"#define SS4_SELECT_COUNT {len(ROSTER)}\n"
        f"#define SS4_STORY_COUNT {STORY_COUNT}\n"
        f"#define SS4_MUSIC_SELECT {len(ROSTER)}\n"
        f"#define SS4_MUSIC_TITLE {len(ROSTER) + 1}\n"
        f"#define SS4_CAMERA_LIMIT {STAGE_WIDTH - 160}\n"
        f"#define SS4_SCENE_DIRECTORY {scene_slot}UL\n"
        f"#define SS4_SOUND_DIRECTORY {scene_slot + len(scene_directory)}UL\n"
        f"#define SS4_SOUND_TAIL {sound_tail_slot}UL\n"
        f"#define SS4_SOUND_SLOT {SOUND_SLOT}UL\n"
        f"#define SS4_SOUND_MAIN_BYTES {SOUND_LIMIT-SOUND_SLOT}UL\n"
        f"#define SS4_STORY_OFFSET {story_offset}UL\n"
        "#define SS4_STORY_PAGES {" + ",".join(map(str, story_pages)) + "}\n"
        # game.c and main.c read the first page and the count as bytes.
        "#define SS4_ENDING_PAGES {" + ",".join(map(str, ending_pages)) + "}\n"
        "#define SS4_ENDING_COUNTS {" + ",".join(map(str, ending_counts)) + "}\n"
        "#define SS4_ENDING_NIBBLES {" + ",".join(map(str, ending_nibbles(ending_times))) + "}\n"
        f"#define SS4_STORY_SLOT {story_slot}UL\n"
        f"#define SS4_MUSIC_PRIMARY_BYTES {HEADROOM_SLOT - 16 - battle_music_slot}UL\n"
        f"#define SS4_STAGE_HEADROOM {STAGE_HEADROOM}\n"
        f"#define SS4_HEADROOM_SLOT {HEADROOM_SLOT:#x}\n"
        f"#define SS4_MUSIC_GAP {MUSIC_GAP}UL\n"
        f"#define SS4_MUSIC_GAP_BYTES {0x3e0000 - MUSIC_GAP}UL\n"
        f"#define SS4_MUSIC_TAIL {BATTLE_MUSIC_TAIL}UL\n"
        f"#define SS4_SELECT_COLUMNS {SELECT_COLUMNS}\n"
        f"#define SS4_MENU_SLOT {menu_slot}UL\n"
        f"#define SS4_CURSOR_SLOT {menu_slot + 2 * 25600}\n"
        f"#define SS4_CURSOR_WIDTH {CURSOR_WIDTH}\n"
        f"#define SS4_CURSOR_HEIGHT {CURSOR_HEIGHT}\n"
        f"#define SS4_CURSOR_X {CURSOR_X[0]}\n"
        f"#define SS4_CURSOR_COLUMN {CURSOR_X[1] - CURSOR_X[0]}\n"
        f"#define SS4_CURSOR_Y {CURSOR_Y[0]}\n"
        f"#define SS4_CURSOR_ROW {CURSOR_Y[1] - CURSOR_Y[0]}\n"
        f"#define SS4_DUEL_WIDTH {DUEL_WIDTH}\n"
        f"#define SS4_DUEL_HEIGHT {DUEL_HEIGHT}\n"
        f"#define SS4_DUEL_TOP {DUEL_TOP}\n"
        f"#define SS4_DUEL_GRID_Y {DUEL_GRID_Y}\n"
        f"#define SS4_DUEL_GRID_ROW {DUEL_GRID_ROW}\n"
        f"#define SS4_DUEL_FRAMES {DUEL_FRAMES}\n"
    )

    source = meta["archive_audio_directory"]
    directory_data = bytearray(original[source:source + meta["boot_directory_bytes"]])
    for i, banks in enumerate(fighter_banks):
        normal, alternate = (sound_source(bank) for bank in banks)
        stage_offset = stage_offsets[OPPONENT_STAGE[i]]
        struct.pack_into("<4I", directory_data, meta["fighter_directory_delta"] + 16 * i,
                         normal, alternate, len(banks[0]), stage_offset)
    music_locations = {name: (append(bank), len(bank)) for name, bank in stage_banks.items()}
    music_sizes = []
    for i, (fighter, _) in enumerate(ROSTER):
        source, size = music_locations[STAGE_TRACK.get(fighter, fighter)]
        struct.pack_into("<2I", directory_data, meta["music_directory_delta"] + 8 * i, source, size)
        music_sizes.append(size)
    audio_directory = b"".join(struct.pack("<IH", s["offset"], s["quads"]) for s in segments)
    audio_directory += bytes(value for track in tracks for value in track)
    if len(audio_directory) > meta["fighter_directory_delta"]:
        raise ValueError("Arcade music descriptors overlap the fighter directory")
    directory_data[:meta["fighter_directory_delta"]] = audio_directory.ljust(meta["fighter_directory_delta"], b"\0")
    replace_defines("audio_assets.h", AUDIO_SEGMENT_COUNT=len(segments))
    # Keep the Samurai Shodown extension after the inherited boot copy plan.
    bank_directory = meta["boot_plan_delta"] + 12 * len(plan)
    required = bank_directory + 16 * len(ROSTER)
    directory_data.extend(bytes(max(0, required - len(directory_data))))
    if SOUND_LIMIT + required + len(scene_directory) + len(sound_directory) > 0x3d0000:
        raise ValueError("Boot directory overlaps the framebuffer")
    for i, entry in enumerate(plan):
        struct.pack_into("<3I", directory_data, meta["boot_plan_delta"] + i * 12, *entry)
    for i, (rows, start, end) in enumerate(zip(fighter_rows, combat_starts, combat_ends)):
        struct.pack_into("<4I", directory_data, bank_directory + i * 16,
                         sound_source(rows), len(rows), sound_source(combat[start:end]), end - start)
    directory_data[required:] = scene_directory + sound_directory
    directory_offset = append(directory_data)
    (OUT / "WALK.DAT").write_bytes(data)
    replace_defines("archive_assets.h", ARCHIVE_BYTES=f"{len(data)}UL",
                    ARCHIVE_AUDIO_DIRECTORY=f"{directory_offset}UL", BOOT_PLAN_COUNT=len(plan),
                    MUSIC_SLOT=f"{battle_music_slot}UL", AUDIO_DIRECTORY_BYTES=len(directory_data),
                    BOOT_BYTES=f"{sum(p[2] for p in plan) + len(directory_data)}UL")
    replace_defines("fmv_assets.h", BOOT_RESIDENT_BYTES=f"{sum(p[2] for p in plan[4:menu_boot_index])}UL")
    replace_defines("assets.h", WALK_BOUNDS_OFFSET=f"{bounds_slot}UL", SUPER_BG_OFFSET=f"{super_bg_slot}UL",
                    PROJECTILE_WIDTH=32, PROJECTILE_HEIGHT=48, ALTERNATE_GRAPHICS_DELTA=f"{graphics_stride}UL", HUD_DARK=1, HUD_LIFE=2, HUD_LIGHT=3, HUD_EMPTY=3,
                    HUD_SUPER0=2, HUD_SUPER1=2, SUPER_BG_COLOR=0)
    replace_defines("stage_scroll.h", WALK_SCROLL_RATES="{" + ",".join(["128"] * 128) + "}")
    meta.update(archive_bytes=len(data), boot_plan=plan, archive_audio_directory=directory_offset,
                boot_directory_bytes=len(directory_data),
                audio_music_sizes=music_sizes + [sum(s["quads"] * 4 for s in segments[first:end])
                                                for first, end, _ in tracks[-2:]],
                audio_music_slot=battle_music_slot, audio_tracks=tracks, audio_segments=segments,
                samsho4_fighter_bank_bytes=bank_capacity,samsho4_match_graphics_bytes=pair_capacity,
                samsho4_match_sound_tail_slots=tail_slots,samsho4_match_sound_tail_sizes=tail_sizes,
                samsho4_fight_art_sound_end=fight_end,samsho4_menu_overlays_fight_art=True,samsho4_dark_background_reserved=False,
                samsho4_matchup_metadata_bytes=2 * (bounds_stride + combat_stride),
                audio_descriptor_offset=SOUND_SLOT, samsho4_sound_bytes=len(boot_sound), samsho4_match_sound_max=max(e+t for e,(_,_,_,t) in zip(sound_extents,sound_banks)),
                row_bounds_offset=bounds_slot, frame_table_offset=frame_table,
                samsho4_combat_offset=combat_offset, samsho4_combat_bytes=len(combat),samsho4_metadata_slot=metadata_slot,samsho4_metadata_bytes=len(metadata))
    # Menu previews, endings and battle assets reuse the same SPI addresses.
    # Report their physical union instead of adding mutually exclusive copies.
    meta['samsho4_spi_regions']=[(target,size) for _,target,size in plan if size]+[
        (meta['sprite_offset'],pair_capacity), (16,25600),
        (bounds_slot,2*(bounds_stride+combat_stride)), (metadata_slot,len(metadata)), (super_bg_slot,25600),
        (SOUND_SLOT,max(sound_extents)),
        *[(base,size) for base,size in zip(tail_slots,tail_sizes) if size],
        (battle_music_slot,min(max(music_sizes),HEADROOM_SLOT-16-battle_music_slot)),
        (MUSIC_GAP,max(0,min(0x3e0000-MUSIC_GAP,max(music_sizes)-(HEADROOM_SLOT-16-battle_music_slot)))),
        (BATTLE_MUSIC_TAIL,max(0,max(music_sizes)-(HEADROOM_SLOT-16-battle_music_slot)-(0x3e0000-MUSIC_GAP))),
        (HEADROOM_SLOT-16,16+HEADROOM_BYTES),
        (SOUND_LIMIT,len(directory_data)),(0x3d0000,25600),(0x3e0000,25600)]
    (OUT / "assets.json").write_text(json.dumps(meta, indent=2) + "\n")


def main():
    global OUT
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--captures',type=Path,help='Reuse a complete retained MAME capture tree')
    parser.add_argument('--output',type=Path,help='Build and validate in a separate output directory')
    args=parser.parse_args()
    if args.output:OUT=args.output.resolve()
    if not (BASE / "WALK.DAT").is_file():
        subprocess.run([sys.executable, str(ROOT / "tools/build_assets.py")], cwd=ROOT, check=True)
    meta = json.loads((BASE / "assets.json").read_text())
    OUT.mkdir(parents=True, exist_ok=True)
    for path in BASE.iterdir():
        if path.is_file() and (path.suffix in (".h", ".inc") or path.name == "roster-assets.json"):
            shutil.copyfile(path, OUT / path.name)
    if args.captures:
        archive(args.captures.resolve(),meta)
        package()
        return
    with tempfile.TemporaryDirectory(prefix="capture-", dir=OUT) as temp:
        directory = Path(temp)
        capture(directory / "stage", "capture_samsho4.lua", 46, SAMSHO4_CAPTURE_FIELDS="2152",
                SAMSHO4_CAPTURE_FRONTEND="1")
        capture(directory / "amakusa-stage", "capture_samsho4_dialogue.lua", 246,
                SAMSHO4_FIGHTER="haohmaru", SAMSHO4_CAPTURE_AMAKUSA_STAGE="1")
        capture(directory / "rounds", "capture_samsho4_rounds.lua", 55)
        capture(directory / "effects", "capture_samsho4_combat.lua", 70, SAMSHO4_CAPTURE_EFFECTS="1")
        panoramas = directory / "panoramas"
        panoramas.mkdir()
        for center in (80, 320, 560):
            capture(panoramas / str(center), "capture_samsho4_dialogue.lua", 260,
                    SAMSHO4_FIGHTER="haohmaru", SAMSHO4_STAGE_PAN=str(center))
        (directory / "dialogue").mkdir()
        (directory / "victory").mkdir()
        (directory / "knockdown").mkdir()
        (directory / 'down-attacks').mkdir()
        (directory / 'leaping').mkdir()
        (directory / "rising-reactions").mkdir()
        for attacker in ("haohmaru", "genjuro"):
            (directory / "rising-reactions" / attacker).mkdir()
        for category in ('visuals','final-victory','no-contest','dash-visuals','special-visuals','movement-visuals'):
            (directory/category).mkdir()
        for button in ('C','D','air'):(directory/'finishes'/button).mkdir(parents=True)
        for name, fighter in ROSTER:
            capture(directory/'down-attacks'/name,'capture_samsho4_combat.lua',80,
                    SAMSHO4_FIGHTER=name,SAMSHO4_SPECIAL_DELAY='1',SAMSHO4_SOUND_OWNERS='1',
                    SAMSHO4_SPECIAL_PLAN='3:A:gap48:pursuitwhiff,3:A:gap48:pursuit,3:A:gap48:pursuitalternate,8:A:gap48:pursuit')
            capture(directory/'leaping'/name,'capture_samsho4_combat.lua',80,
                    SAMSHO4_FIGHTER=name,SAMSHO4_SPECIAL_DELAY='1',SAMSHO4_SOUND_OWNERS='1',SAMSHO4_PURSUIT_TRACE='1',
                    SAMSHO4_SPECIAL_PLAN='8:A:gap48:pursuitwhiff,8:A:gap48:pursuit,8:A:gap48:pursuitalternate,8:A:gap114:pursuit')
            capture(directory/'visuals'/name,'capture_samsho4_combat.lua',110,
                    SAMSHO4_FIGHTER=name,SAMSHO4_VISUAL_CAPTURE='1')
            capture(directory/'final-victory'/name,'capture_samsho4_combat.lua',100,
                    SAMSHO4_FIGHTER=name,SAMSHO4_FINISH_CAPTURE='1')
            for button in ('C','D','air'):
                capture(directory/'finishes'/button/name,'capture_samsho4_combat.lua',100,
                        SAMSHO4_FIGHTER=name,SAMSHO4_FINISH_CAPTURE='1',SAMSHO4_KNOCKDOWN='1',
                        SAMSHO4_FINISH_BUTTON='D' if button=='D' else 'C',
                        SAMSHO4_FINISH_AIR='1' if button=='air' else '0')
            if (name,fighter) in ROSTER[:11]:
                capture(directory/'no-contest'/name,'capture_samsho4_combat.lua',100,
                        SAMSHO4_FIGHTER=name,SAMSHO4_FINISH_CAPTURE='1',SAMSHO4_KNOCKDOWN='1',
                        SAMSHO4_FINISH_FAR='1',SAMSHO4_NO_CONTEST='1')
            for attacker in ("haohmaru", "genjuro"):
                capture(directory / "rising-reactions" / attacker / name, "capture_samsho4_combat.lua", 80,
                        SAMSHO4_FIGHTER=name, SAMSHO4_KNOCKDOWN="1", SAMSHO4_KNOCKDOWN_ATTACKER=attacker,
                        SAMSHO4_SPECIAL_DELAY="1" if attacker == "genjuro" else "0",
                        SAMSHO4_SPECIAL_PLAN=",".join(f"623:{button}:near:{'ground' if attacker == 'genjuro' else 'close'}"
                                                     for button in "ABC"))
            capture(directory / "knockdown" / name, "capture_samsho4_combat.lua", 60,
                    SAMSHO4_FIGHTER=name, SAMSHO4_KNOCKDOWN="1",
                    SAMSHO4_SPECIAL_PLAN="623:C:near:close")
            capture(directory / "victory" / name, "capture_samsho4_combat.lua", 70,
                    SAMSHO4_FIGHTER=name, SAMSHO4_VICTORY="1")
            if (name, fighter) in ROSTER[:STORY_COUNT]:
                capture(directory / "dialogue" / name, "capture_samsho4_dialogue.lua", 460,
                        SAMSHO4_FIGHTER=name)
            capture(directory / name, "capture_samsho4_combat.lua", 285 if fighter else 220,
                    SAMSHO4_FIGHTER=name)
        executions=directory/'execution-reactions';executions.mkdir()
        for attacker,(button,far) in EXECUTION_SETUPS.items():
            if attacker=='haohmaru':continue
            (executions/attacker).mkdir()
            for name,_ in ROSTER[:11]:
                button,far=execution_setup(attacker,name)
                capture(executions/attacker/name,'capture_samsho4_combat.lua',100,
                        SAMSHO4_FIGHTER=name,SAMSHO4_KNOCKDOWN='1',SAMSHO4_KNOCKDOWN_ATTACKER=attacker,
                        SAMSHO4_FINISH_CAPTURE='1',SAMSHO4_NO_CONTEST='1',
                        SAMSHO4_FINISH_BUTTON=button,SAMSHO4_FINISH_FAR='1' if far else '0')
        movement = directory / "movement"
        movement.mkdir()
        for name, _ in ROSTER:
            capture(movement / name, "capture_samsho4_combat.lua", 72,
                    SAMSHO4_FIGHTER=name, SAMSHO4_MOVEMENT="1")
        dash = directory / "dash-attacks"
        dash.mkdir()
        for name, _ in ROSTER:
            capture(dash / name, "capture_samsho4_combat.lua", 70,
                    SAMSHO4_FIGHTER=name, SAMSHO4_DASH_ATTACKS="1")
        system=directory/'system-actions';system.mkdir()
        for name,_ in ROSTER:
            capture(system/name,'capture_samsho4_combat.lua',150,SAMSHO4_FIGHTER=name,
                    SAMSHO4_SPECIAL_PLAN=SYSTEM_PLAN,SAMSHO4_SPECIAL_DELAY='1',
                    SAMSHO4_SPECIAL_INVULNERABLE='1',SAMSHO4_VISUAL_CAPTURE='1',
                    SAMSHO4_SYSTEM_HOLD_DIRECTION='1',SAMSHO4_SYSTEM_CONTACT='1' if name=='hanzo' else '0')
        guards=directory/'system-guards';guards.mkdir()
        for name,_ in ROSTER:
            capture(guards/name,'capture_samsho4_combat.lua',100,SAMSHO4_FIGHTER=name,
                    SAMSHO4_SPECIAL_PLAN=SYSTEM_GUARD_PLAN,SAMSHO4_SPECIAL_DELAY='1',
                    SAMSHO4_SYSTEM_HOLD_DIRECTION='1',SAMSHO4_SYSTEM_GUARD_HOLD='1',
                    SAMSHO4_SPECIAL_TRACE_ONLY='1',SAMSHO4_SYSTEM_CONTACT='1' if name=='hanzo' else '0')
        guard_breaks=directory/'guard-breaks';guard_breaks.mkdir()
        for name,_ in ROSTER:
            capture(guard_breaks/name,'capture_samsho4_combat.lua',100,SAMSHO4_FIGHTER=name,
                    SAMSHO4_SPECIAL_PLAN='6:C:gap20:ground,4:C:gap20:ground,6:C:gap20:escape'+('34' if name=='amakusa' else '35'),
                    SAMSHO4_SPECIAL_DELAY='1',SAMSHO4_CAPTURE_ORIGIN='140',
                    SAMSHO4_SYSTEM_HOLD_DIRECTION='1',SAMSHO4_GUARD_MOTION='1',SAMSHO4_SOUND_OWNERS='1')
        extra=directory/'guard-extra-fixed';extra.mkdir()
        capture(extra/'hanzo-whiff','capture_samsho4_combat.lua',85,SAMSHO4_FIGHTER='hanzo',
                SAMSHO4_SPECIAL_PLAN='6:C:gap20:escape35',SAMSHO4_SPECIAL_DELAY='1',
                SAMSHO4_CAPTURE_ORIGIN='140',SAMSHO4_SYSTEM_HOLD_DIRECTION='1',SAMSHO4_GUARD_MOTION='1')
        recovery=directory/'recovery';recovery.mkdir()
        for label,attacker in (('normal','haohmaru'),('alternate','zankuro')):
            (recovery/label).mkdir()
            for name,_ in ROSTER:
                capture(recovery/label/name,'capture_samsho4_combat.lua',85,
                        SAMSHO4_FIGHTER=name,SAMSHO4_KNOCKDOWN='1',SAMSHO4_KNOCKDOWN_ATTACKER=attacker,
                        SAMSHO4_SPECIAL_PLAN='623:C:near:ground,623:C:near:recoverup,623:C:near:recoverleft,623:C:near:recoverright',
                        SAMSHO4_SPECIAL_DELAY='1',SAMSHO4_CAPTURE_ORIGIN='140',SAMSHO4_RECOVERY_MOTION='1')
            (recovery/('motion_'+label)).symlink_to(recovery/label,target_is_directory=True)
        healing=directory/'healing';healing.mkdir()
        for side,attacker in (('normal','haohmaru'),('alternate','zankuro')):
            (healing/side).mkdir()
            for name,_ in ROSTER:
                capture(healing/side/name,'capture_samsho4_combat.lua',85,
                        SAMSHO4_FIGHTER=name,SAMSHO4_KNOCKDOWN='1',SAMSHO4_KNOCKDOWN_ATTACKER=attacker,
                        SAMSHO4_SPECIAL_PLAN='623:C:near:recoverhealAspamlen80delay5',
                        SAMSHO4_SPECIAL_DELAY='1',SAMSHO4_CAPTURE_ORIGIN='140',
                        SAMSHO4_RECOVERY_MOTION='1',SAMSHO4_RECOVERY_CONTROL='1',
                        SAMSHO4_HEAL_VISUALS='1' if side=='normal' and name=='haohmaru' else '0')
        repairs=directory/'reaction-repairs';repairs.mkdir()
        capture(repairs/'haohmaru','capture_samsho4_combat.lua',85,SAMSHO4_FIGHTER='haohmaru',
                SAMSHO4_SPECIAL_PLAN='421:A:near:ground,421:B:near:ground,421:C:near:ground',
                SAMSHO4_SPECIAL_DELAY='1',SAMSHO4_SYSTEM_HOLD_DIRECTION='1',
                SAMSHO4_REACTION_MOTION='1',SAMSHO4_CAPTURE_ORIGIN='140')
        specials = directory / "specials"
        specials.mkdir()
        for name in DIRECT:
            plan = direct_cases(name)
            capture(specials / name, "capture_samsho4_combat.lua", 50 + 7 * len(plan),
                    SAMSHO4_FIGHTER=name, SAMSHO4_SPECIAL_PLAN=encode_plan(plan),
                    **direct_capture_options(name))
        for name,_ in ROSTER:
            capture(directory/'dash-visuals'/name,'capture_samsho4_combat.lua',70,
                    SAMSHO4_FIGHTER=name,SAMSHO4_DASH_ATTACKS='1',SAMSHO4_VISUAL_CAPTURE='1')
        for name in DIRECT:
            plan=direct_cases(name)
            capture(directory/'special-visuals'/name,'capture_samsho4_combat.lua',50+7*len(plan),
                    SAMSHO4_FIGHTER=name,SAMSHO4_SPECIAL_PLAN=encode_plan(plan),SAMSHO4_VISUAL_CAPTURE='1',
                    **direct_capture_options(name))
        capture(directory/'movement-visuals'/'haohmaru','capture_samsho4_combat.lua',72,
                SAMSHO4_FIGHTER='haohmaru',SAMSHO4_MOVEMENT='1',SAMSHO4_VISUAL_CAPTURE='1')
        capture(directory / "tornado", "capture_samsho4_combat.lua", 100,
                SAMSHO4_SPECIAL_PLAN="236:A:far:ground,236:B:far:ground,236:C:far:ground,"
                                     "236:A:near:ground,236:B:near:ground,236:C:near:ground",
                SAMSHO4_SPECIAL_STEP="1", SAMSHO4_TORNADO="1", SAMSHO4_SPECIAL_INVULNERABLE="1")
        music = directory / "music"
        music.mkdir()
        for scene in CUTS:
            capture(music / scene, "capture_samsho4_music.lua", 280 if scene == "amakusa" else 112, record_music=True,
                    SAMSHO4_MUSIC_SCENE=scene)
        archive(directory, meta)
    package()


def package():
    env = dict(os.environ, SAMSHO4_BUILD="1", SFA2_NET="1", SFA2_ROLLBACK="0", SFA2_FULL_ROSTER="0",
               SFA2_PLAYABLE="1", SFA2_RELINK_OUTPUT=str(OUT))
    subprocess.run([sys.executable, str(ROOT / "tools/relink_fifo.py")], cwd=ROOT, env=env, check=True)
    candidate = OUT / "SAMSHO4.uze"
    checks = json.loads((OUT / "package-checks.json").read_text())
    if not checks["passed"] or checks["rom_sha256"] != hashlib.sha256(candidate.read_bytes()).hexdigest():
        raise ValueError("Packed Samurai Shodown IV ROM failed validation")
    # Candidate output stays isolated until the caller completes runtime checks.
    target = ROOT / "default/SAMSHO4.UZE" if OUT == ROOT/'build/samsho4' else OUT/'SAMSHO4.UZE'
    temporary = target.with_suffix(".tmp")
    shutil.copyfile(candidate, temporary)
    temporary.replace(target)
    print(f"Built {target}\nSHA256 {checks['rom_sha256']}")


if __name__ == "__main__":
    main()
