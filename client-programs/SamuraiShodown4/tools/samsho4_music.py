"""Encode the isolated MVS music captures for the existing ADPCM4 mixer."""
import json
import subprocess
import wave

import numpy as np

from audio_encode4 import encode4_continuous

RATE = 15180
# Cue-relative seconds. Battle excerpts loop between matching phrases.
# The title uses the closing phrase of the attract opening, when the logo appears.
CUTS = {
    "haohmaru": (0.12, 7.2, 47.096),
    "genjuro": (0.20, 21.5, 53.0405),
    "kazuki": (0.20, 3.4, 43.440),
    "jubei": (0.24, 13.4, 37.8255),
    "sogetsu": (11.05, 13.6, 53.4355),
    "shizumaru": (0.20, 1.0, 37.0),
    "amakusa": (0.20, 8.0, 18.65733),
    "title": (55.40, None, 61.40),
    "select": (0.02, 0.70, 43.3985),
}
# Jubei and Kyoshiro start the same arcade stage track.
STAGE_TRACK = {"kyoshiro": "jubei", "ukyo": "haohmaru", "charlotte": "jubei",
               "gaira": "genjuro", "hanzo": "genjuro", "zankuro": "amakusa"}


def read_track(directory, name, maximum_bytes=None):
    frame, time, command = (directory / name / "cue.txt").read_text().split()
    start, loop, end = CUTS[name]
    if maximum_bytes is not None:
        end = min(end, start + (maximum_bytes * 2 - 8) / RATE)
    with wave.open(str(directory / name / "music.wav")) as source:
        rate = source.getframerate()
        channels = source.getnchannels()
        if source.getsampwidth() != 2:
            raise ValueError(f"Expected 16-bit MAME audio for {name}")
        source.setpos(round((float(time) + start) * rate))
        count = round((end - start) * rate)
        pcm = np.frombuffer(source.readframes(count), dtype="<i2").reshape(-1, channels).mean(axis=1)
    if len(pcm) != count or np.sqrt(np.mean(pcm ** 2)) < 100:
        raise ValueError(f"Missing or silent MVS music for {name}")
    pcm -= pcm.mean()
    pcm *= min(0.62 * 32767 / np.max(np.abs(pcm)), 0.10 * 32767 / np.sqrt(np.mean(pcm ** 2)))
    pcm[:240] *= np.linspace(0, 1, 240)
    if loop is not None:
        # Blend into the actual lead-in to the loop point so the seam has
        # continuous audio while the original introduction stays intact.
        index = round((loop - start) * rate)
        length = min(round(rate * 0.04), index)
        weight = np.linspace(0, 1, length)
        pcm[-length:] = pcm[-length:] * (1 - weight) + pcm[index - length:index] * weight
    raw = subprocess.run(["ffmpeg", "-v", "error", "-f", "s16le", "-ar", str(rate), "-ac", "1",
                          "-i", "pipe:0", "-ar", str(RATE), "-f", "u8", "pipe:1"],
                         input=np.rint(pcm).astype("<i2").tobytes(), capture_output=True, check=True).stdout
    loop_at = None if loop is None else (round((loop - start) * RATE) + 4) & ~7
    raw += b"\x80" * (-len(raw) % 8)
    return raw, loop_at, dict(command=command, arcade_frame=int(frame), start=start, loop=loop, end=end)


def export_music(directory, roster, stage_slot, sound_slot, battle_tail, extra_menu, out):
    segments, tracks, references = [], [], {}
    stage_banks, menu_banks = {}, []
    encoded_tracks = {}

    def encode(name, regions):
        capacity = sum(max(0, size) for _, size in regions)
        # Asset growth must fail visibly rather than silently shortening an
        # established arcade music loop to fit the current SPI reservation.
        raw, loop_at, reference = read_track(directory, name)
        first, loop_segment, position = len(segments), 255, 0
        payloads = []
        for slot, capacity in regions:
            blob = bytearray()
            while position < len(raw) and len(blob) < capacity:
                if position == loop_at:
                    loop_segment = len(segments)
                size = min(240000, len(raw) - position, (capacity - len(blob)) * 2)
                if loop_at is not None and position < loop_at:
                    size = min(size, loop_at - position)
                if size % 8:
                    raise ValueError("Music region must end on an ADPCM quad boundary")
                segment = encode4_continuous(raw[position:position + size])
                segments.append(dict(source=name, offset=slot + len(blob), quads=len(segment) // 4))
                blob.extend(segment)
                position += size
            if blob:
                payloads.append((slot, bytes(blob)))
        if position != len(raw):
            raise ValueError(f"MVS music for {name} exceeds SPI space")
        references[name] = dict(reference, bytes=len(raw) // 2, segments=[first, len(segments), loop_segment])
        return (first, len(segments), loop_segment), payloads

    for fighter, _ in roster:
        name = STAGE_TRACK.get(fighter, fighter)
        if name not in stage_banks:
            track, banks = encode(name, [(stage_slot, sound_slot - stage_slot), *battle_tail])
            stage_banks[name] = b"".join(blob for _, blob in banks)
            encoded_tracks[name] = track
        tracks.append(encoded_tracks[name])
    menu_regions = [(stage_slot, sound_slot - stage_slot), *battle_tail, *extra_menu]
    for name in ("title", "select"):
        track, banks = encode(name, menu_regions)
        encoded_tracks[name] = track
        for slot, payload in banks:
            if menu_banks and menu_banks[-1][0] + len(menu_banks[-1][1]) == slot:
                previous_slot, previous = menu_banks.pop()
                menu_banks.append((previous_slot, previous + payload))
            else:
                menu_banks.append((slot, payload))
            index = next(i for i, (base, _) in enumerate(menu_regions) if base == slot)
            base, capacity = menu_regions[index]
            menu_regions[index] = (base + len(payload), capacity - len(payload))
    tracks.extend(encoded_tracks[name] for name in ("select", "title"))
    if len(segments) >= 255:
        raise ValueError("MVS music segment IDs exceed byte range")
    (out / "music-reference.json").write_text(json.dumps(
        dict(rate=RATE, tracks=references, opponent_tracks={name: STAGE_TRACK.get(name, name)
                                                            for name, _ in roster}), indent=2) + "\n")
    return segments, tracks, stage_banks, menu_banks
