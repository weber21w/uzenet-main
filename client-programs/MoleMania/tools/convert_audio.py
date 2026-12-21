#!/usr/bin/env python3
"""Convert captured Game Boy APU behavior to Uzebox patches and SMF-0.

The input contains register/state observations only.  No bytes are copied from
the ROM into the generated files.
"""

from __future__ import annotations

import json
import math
import struct
import subprocess
import sys
from collections import Counter, defaultdict
from pathlib import Path


FRAME_RATE = 60
TICKS_PER_QUARTER = 480
TICKS_PER_FRAME = 16
TEMPO_US = 500_000

CHANNELS = ("pulse1", "pulse2", "wave", "noise")
MIDI_CHANNEL = {"pulse1": 0, "pulse2": 1, "wave": 2, "noise": 3}
TRIGGER_ADDRESS = {
    "pulse1": 0xFF14,
    "pulse2": 0xFF19,
    "wave": 0xFF1E,
    "noise": 0xFF23,
}

PATCH_COMMAND = {
    "PC_ENV_SPEED": 0,
    "PC_NOISE_PARAMS": 1,
    "PC_WAVE": 2,
    "PC_NOTE_UP": 3,
    "PC_NOTE_DOWN": 4,
    "PC_NOTE_CUT": 5,
    "PC_NOTE_HOLD": 6,
    "PC_ENV_VOL": 7,
    "PC_PITCH": 8,
    "PC_TREMOLO_LEVEL": 9,
    "PC_TREMOLO_RATE": 10,
    "PC_SLIDE": 11,
    "PC_SLIDE_SPEED": 12,
    "PC_LOOP_START": 13,
    "PC_LOOP_END": 14,
}

# The input timing is deterministic.  These windows separate the actual effect
# from an initial ball movement and from the music driver's later channel reuse.
EFFECT_HINTS = {
    "dig": ("noise", 102, 164),
    "peek": ("pulse2", 2, 23),
    "resurface": ("pulse1", 5, 180),
    "ball_push": ("pulse2", 1, 30),
    "ball_grab_charge": ("pulse2", 1, 180),
    "ball_throw": ("pulse2", 36, 122),
    "ball_sink": ("pulse2", 205, 234),
    "enemy_hit": ("pulse2", 91, 141),
}

MUSIC_LOOP_HINTS = {
    # Repeats verified from the 120-second APU captures.
    "mode_select": (8, 2352),
    "file_select": (0, 2344),
    "opening_story": (1062, 5459),
    "level1": (262, 6289),
}

MUSIC_PROGRAM = {
    0: 0,  # Game Boy 12.5% -> closest default Uzebox 25% wave
    1: 0,  # Game Boy 25%
    2: 1,  # Game Boy 50%
    3: 2,  # Game Boy 75%
    "wave": 3,
}
SFX_PATCH_BASE = 10


def load_json(path: Path):
    with path.open("r", encoding="utf-8") as handle:
        return json.load(handle)


def midi_pitch(channel: str, frequency_register: int) -> float | None:
    denominator = 2048 - frequency_register
    if denominator <= 0:
        return None
    numerator = 131072 if channel.startswith("pulse") else 65536
    hz = numerator / denominator
    if hz <= 0:
        return None
    return 69 + 12 * math.log2(hz / 440.0)


def melodic_volume(channel: str, state: dict) -> int:
    if channel.startswith("pulse"):
        return int(state["volume"]) * 17
    code = int(state["volumeCode"])
    return {0: 0, 1: 255, 2: 128, 3: 64}.get(code, 0)


def gb_noise_hz(polynomial: int) -> float:
    divisor_code = polynomial & 7
    divisor = 0.5 if divisor_code == 0 else divisor_code
    shift = (polynomial >> 4) & 0x0F
    return 524288.0 / divisor / (2 ** (shift + 1))


def uzebox_noise_params(polynomial: int) -> int:
    divider = max(1, min(63, round(15734.0 / gb_noise_hz(polynomial))))
    short = 1 if polynomial & 0x08 else 0
    return (divider << 1) | short


def gm_drum_note(polynomial: int) -> int:
    hz = gb_noise_hz(polynomial)
    if hz > 9000:
        return 7
    if hz > 4500:
        return 9
    if hz > 1800:
        return 8
    if hz > 700:
        return 6
    if hz > 260:
        return 5
    return 4


def vlq(value: int) -> bytes:
    if value < 0:
        raise ValueError("negative MIDI delta")
    result = [value & 0x7F]
    value >>= 7
    while value:
        result.append(0x80 | (value & 0x7F))
        value >>= 7
    return bytes(reversed(result))


def meta_event(kind: int, payload: bytes) -> bytes:
    return bytes((0xFF, kind)) + vlq(len(payload)) + payload


def sample_signature(sample: dict) -> tuple:
    values = []
    for channel in CHANNELS:
        state = sample[channel]
        values.extend(state[key] for key in sorted(state))
    return tuple(values)


def detect_loop(capture: dict) -> tuple[int, int, bool]:
    """Find a repeated 240-frame state window; fall back to full capture."""
    if capture["name"] in MUSIC_LOOP_HINTS:
        start, end = MUSIC_LOOP_HINTS[capture["name"]]
        if end <= len(capture["samples"]):
            return start, end, True
    samples = capture["samples"]
    signatures = [sample_signature(sample) for sample in samples]
    window = 240
    if len(signatures) < window * 2:
        return 0, len(signatures), False
    buckets: dict[int, list[int]] = defaultdict(list)
    for start in range(0, len(signatures) - window + 1):
        key = hash(tuple(signatures[start:start + 12]))
        for earlier in buckets[key]:
            if start - earlier < window:
                continue
            if signatures[earlier:earlier + window] == signatures[start:start + window]:
                return earlier, start, True
        buckets[key].append(start)
    return 0, len(signatures), False


def add_midi_event(events: list, tick: int, priority: int, data: bytes):
    events.append((tick, priority, len(events), data))


def convert_music(capture: dict, output: Path) -> tuple[dict, list]:
    samples = capture["samples"]
    loop_start, loop_end, detected = detect_loop(capture)
    events: list[tuple[int, int, int, bytes]] = []

    add_midi_event(events, 0, 0, meta_event(0x03, capture["name"].encode("ascii")))
    add_midi_event(events, 0, 0, meta_event(0x51, TEMPO_US.to_bytes(3, "big")))
    add_midi_event(events, 0, 1, meta_event(0x58, bytes((4, 2, 24, 8))))
    for channel in (0, 1, 2):
        for controller, value in ((101, 0), (100, 0), (6, 2), (38, 0)):
            add_midi_event(events, 0, 2, bytes((0xB0 | channel, controller, value)))

    add_midi_event(events, loop_start * TICKS_PER_FRAME, 3,
                   meta_event(0x06, b"S"))

    trigger_frames = {channel: set() for channel in CHANNELS}
    for write in capture["writes"]:
        for channel, address in TRIGGER_ADDRESS.items():
            if write["address"] == address and write["value"] & 0x80:
                trigger_frames[channel].add(write["frame"])

    note_counts = {}
    for channel in ("pulse1", "pulse2", "wave"):
        midi_channel = MIDI_CHANNEL[channel]
        active_note = None
        active_bend = None
        active_volume = None
        active_program = None
        note_count = 0
        for frame, sample in enumerate(samples[:loop_end]):
            state = sample[channel]
            program = MUSIC_PROGRAM["wave"] if channel == "wave" else \
                MUSIC_PROGRAM[int(state["duty"])]
            pitch = midi_pitch(channel, int(state["frequency"]))
            volume = melodic_volume(channel, state)
            audible = bool(state["active"] and pitch is not None and volume)
            note = max(0, min(127, round(pitch))) if audible else None
            bend = max(0, min(16383, round(8192 + (pitch - note) * 4096))) \
                if audible else None
            retrigger = frame in trigger_frames[channel]
            tick = frame * TICKS_PER_FRAME
            if program != active_program or frame in (0, loop_start):
                add_midi_event(events, tick, 4,
                               bytes((0xC0 | midi_channel, program)))
                active_program = program
            if active_note is not None and (not audible or note != active_note or retrigger):
                add_midi_event(events, tick, 5,
                               bytes((0x90 | midi_channel, active_note, 0)))
                active_note = None
            if audible and active_note is None:
                velocity = max(1, min(127, round(volume / 2)))
                add_midi_event(events, tick, 7,
                               bytes((0x90 | midi_channel, note, velocity)))
                active_note = note
                active_volume = volume
                active_bend = None
                note_count += 1
            if audible and bend != active_bend:
                add_midi_event(events, tick, 6, bytes((
                    0xE0 | midi_channel, bend & 0x7F, (bend >> 7) & 0x7F)))
                active_bend = bend
            if audible and volume != active_volume:
                add_midi_event(events, tick, 6, bytes((
                    0xB0 | midi_channel, 11, max(0, min(127, round(volume / 2))))))
                active_volume = volume
            elif frame == loop_start:
                add_midi_event(events, tick, 6, bytes((
                    0xB0 | midi_channel, 11, max(0, min(127, round(volume / 2))))))
        if active_note is not None:
            add_midi_event(events, loop_end * TICKS_PER_FRAME, 5,
                           bytes((0x90 | midi_channel, active_note, 0)))
        note_counts[channel] = note_count

    noise_note_count = 0
    for frame in sorted(trigger_frames["noise"]):
        if frame >= loop_end:
            continue
        state = samples[frame]["noise"]
        if not state["active"] or not state["volume"]:
            continue
        note = gm_drum_note(int(state["polynomial"]))
        velocity = max(1, min(127, round(int(state["volume"]) * 127 / 15)))
        tick = frame * TICKS_PER_FRAME
        add_midi_event(events, tick, 7, bytes((0x93, note, velocity)))
        add_midi_event(events, tick + TICKS_PER_FRAME * 2, 5,
                       bytes((0x93, note, 0)))
        noise_note_count += 1
    note_counts["noise"] = noise_note_count

    end_tick = loop_end * TICKS_PER_FRAME
    add_midi_event(events, end_tick, 8, meta_event(0x06, b"E"))
    add_midi_event(events, end_tick, 9, meta_event(0x2F, b""))
    events.sort(key=lambda item: (item[0], item[1], item[2]))
    track = bytearray()
    previous_tick = 0
    for tick, _priority, _sequence, data in events:
        track.extend(vlq(tick - previous_tick))
        track.extend(data)
        previous_tick = tick
    header = b"MThd" + struct.pack(">IHHH", 6, 0, 1, TICKS_PER_QUARTER)
    output.write_bytes(header + b"MTrk" + struct.pack(">I", len(track)) + track)
    report = {
        "file": output.name,
        "frames": loop_end,
        "seconds": round(loop_end / FRAME_RATE, 3),
        "loopStartFrame": loop_start,
        "loopEndFrame": loop_end,
        "loopDetected": detected,
        "noteEvents": note_counts,
    }
    return report, events


def differing_frames(effect: dict, channel: str) -> list[int]:
    action = effect["action"]["samples"]
    baseline = effect["baseline"]["samples"]
    return [index for index, (left, right) in enumerate(zip(action, baseline))
            if left[channel] != right[channel]]


def unique_trigger_score(effect: dict, channel: str) -> int:
    address = TRIGGER_ADDRESS[channel]
    action = Counter((write["frame"], write["value"])
                     for write in effect["action"]["writes"]
                     if write["address"] == address and write["value"] & 0x80)
    baseline = Counter((write["frame"], write["value"])
                       for write in effect["baseline"]["writes"]
                       if write["address"] == address and write["value"] & 0x80)
    return sum((action - baseline).values())


def choose_effect_channel(effect: dict) -> tuple[str, list[int]]:
    scores = []
    for channel in CHANNELS:
        frames = differing_frames(effect, channel)
        score = len(frames) + unique_trigger_score(effect, channel) * 18
        scores.append((score, channel, frames))
    _score, channel, frames = max(scores, key=lambda item: item[0])
    if not frames:
        frames = [0, min(30, effect["action"]["frameCount"] - 1)]
    return channel, frames


def effect_window(frames: list[int], frame_count: int) -> tuple[int, int]:
    groups = []
    start = previous = frames[0]
    for frame in frames[1:]:
        if frame - previous > 3:
            groups.append((start, previous))
            start = frame
        previous = frame
    groups.append((start, previous))
    substantial = [group for group in groups if group[1] - group[0] >= 2]
    chosen = substantial[0] if substantial else max(groups, key=lambda item: item[1] - item[0])
    return max(0, chosen[0] - 1), min(frame_count, chosen[1] + 3)


def duty_wave(duty: int) -> int:
    return {0: 3, 1: 3, 2: 4, 3: 5}.get(duty, 4)


def patch_events(effect: dict, channel: str, start: int, end: int):
    samples = effect["action"]["samples"]
    events: list[tuple[int, str, int]] = []
    last_active = False
    last_volume = None
    last_note = None
    last_tone = None

    for frame in range(start, end):
        state = samples[frame][channel]
        time = frame - start
        active = bool(state["active"])
        if channel == "noise":
            volume = int(state["volume"]) * 17
            tone = uzebox_noise_params(int(state["polynomial"]))
            if tone != last_tone:
                events.append((time, "PC_NOISE_PARAMS", tone))
                last_tone = tone
        else:
            volume = melodic_volume(channel, state)
            pitch = midi_pitch(channel, int(state["frequency"]))
            note = max(0, min(127, round(pitch))) if pitch is not None else 80
            tone = duty_wave(int(state.get("duty", 2))) if channel != "wave" else 2
            if tone != last_tone:
                events.append((time, "PC_WAVE", tone))
                last_tone = tone
            if active and note != last_note:
                events.append((time, "PC_PITCH", note))
                last_note = note
        if active and volume != last_volume:
            events.append((time, "PC_ENV_VOL", volume))
            last_volume = volume
        if last_active and not active:
            events.append((time, "PC_NOTE_CUT", 0))
        last_active = active

    events.append((max(1, end - start), "PC_NOTE_CUT", 0))
    deduplicated = []
    seen = set()
    for event in events:
        if event not in seen:
            deduplicated.append(event)
            seen.add(event)
    deduplicated.sort(key=lambda item: (item[0], PATCH_COMMAND[item[1]]))
    return deduplicated


def c_identifier(name: str) -> str:
    return "".join(character.upper() if character.isalnum() else "_"
                   for character in name)


def emit_patches(effects: list[dict], output: Path) -> list[dict]:
    report = []
    arrays = [
        "static const char mm_patch_music_square25[] PROGMEM = {\n"
        "    0, PC_WAVE, 3, 0, PC_ENV_VOL, 255, 0, PATCH_END\n};",
        "static const char mm_patch_music_square50[] PROGMEM = {\n"
        "    0, PC_WAVE, 4, 0, PC_ENV_VOL, 255, 0, PATCH_END\n};",
        "static const char mm_patch_music_square75[] PROGMEM = {\n"
        "    0, PC_WAVE, 5, 0, PC_ENV_VOL, 255, 0, PATCH_END\n};",
        "static const char mm_patch_music_wave[] PROGMEM = {\n"
        "    0, PC_WAVE, 2, 0, PC_ENV_VOL, 255, 0, PATCH_END\n};",
        "static const char mm_patch_music_noise_low[] PROGMEM = {\n"
        "    0, PC_NOISE_PARAMS, 126, 0, PC_ENV_VOL, 255, "
        "2, PC_NOTE_CUT, 0, 0, PATCH_END\n};",
        "static const char mm_patch_music_noise_mid[] PROGMEM = {\n"
        "    0, PC_NOISE_PARAMS, 108, 0, PC_ENV_VOL, 255, "
        "2, PC_NOTE_CUT, 0, 0, PATCH_END\n};",
        "static const char mm_patch_music_noise_upper_mid[] PROGMEM = {\n"
        "    0, PC_NOISE_PARAMS, 32, 0, PC_ENV_VOL, 255, "
        "2, PC_NOTE_CUT, 0, 0, PATCH_END\n};",
        "static const char mm_patch_music_noise_high[] PROGMEM = {\n"
        "    0, PC_NOISE_PARAMS, 2, 0, PC_ENV_VOL, 255, "
        "2, PC_NOTE_CUT, 0, 0, PATCH_END\n};",
        "static const char mm_patch_music_noise_short[] PROGMEM = {\n"
        "    0, PC_NOISE_PARAMS, 8, 0, PC_ENV_VOL, 255, "
        "2, PC_NOTE_CUT, 0, 0, PATCH_END\n};",
        "static const char mm_patch_music_noise_metallic[] PROGMEM = {\n"
        "    0, PC_NOISE_PARAMS, 4, 0, PC_ENV_VOL, 255, "
        "2, PC_NOTE_CUT, 0, 0, PATCH_END\n};",
    ]
    table = [
        "    [MM_PATCH_MUSIC_SQUARE25] = {0, 0, mm_patch_music_square25, 0, 0}",
        "    [MM_PATCH_MUSIC_SQUARE50] = {0, 0, mm_patch_music_square50, 0, 0}",
        "    [MM_PATCH_MUSIC_SQUARE75] = {0, 0, mm_patch_music_square75, 0, 0}",
        "    [MM_PATCH_MUSIC_WAVE] = {0, 0, mm_patch_music_wave, 0, 0}",
        "    [MM_PATCH_MUSIC_NOISE_LOW] = {1, 0, mm_patch_music_noise_low, 0, 0}",
        "    [MM_PATCH_MUSIC_NOISE_MID] = {1, 0, mm_patch_music_noise_mid, 0, 0}",
        "    [MM_PATCH_MUSIC_NOISE_UPPER_MID] = {1, 0, mm_patch_music_noise_upper_mid, 0, 0}",
        "    [MM_PATCH_MUSIC_NOISE_HIGH] = {1, 0, mm_patch_music_noise_high, 0, 0}",
        "    [MM_PATCH_MUSIC_NOISE_SHORT] = {1, 0, mm_patch_music_noise_short, 0, 0}",
        "    [MM_PATCH_MUSIC_NOISE_METALLIC] = {1, 0, mm_patch_music_noise_metallic, 0, 0}",
    ]
    enum_names = []
    for effect in effects:
        name = effect["name"]
        enum_name = "MM_PATCH_" + c_identifier(name)
        array_name = "mm_patch_" + name
        if name in EFFECT_HINTS:
            channel, start, end = EFFECT_HINTS[name]
        else:
            channel, frames = choose_effect_channel(effect)
            start, end = effect_window(frames, effect["action"]["frameCount"])
        events = patch_events(effect, channel, start, end)
        stream = []
        previous_time = 0
        for time, command, parameter in events:
            delta = time - previous_time
            while delta > 255:
                stream.extend((255, "PC_ENV_VOL", 255))
                delta -= 255
            stream.extend((delta, command, parameter))
            previous_time = time
        stream.extend((0, "PATCH_END"))
        rendered = []
        for value in stream:
            rendered.append(str(value) if isinstance(value, int) else value)
        rows = [", ".join(rendered[index:index + 9])
                for index in range(0, len(rendered), 9)]
        arrays.append("static const char %s[] PROGMEM = {\n    %s\n};" %
                      (array_name, ",\n    ".join(rows)))
        patch_type = 1 if channel == "noise" else 0
        table.append("    [%s] = {%d, 0, %s, 0, 0}" %
                     (enum_name, patch_type, array_name))
        enum_names.append(enum_name)
        report.append({
            "name": name,
            "patch": enum_name,
            "sourceChannel": channel,
            "sourceStartFrame": start,
            "sourceEndFrame": end,
            "durationFrames": end - start,
            "commandCount": len(events),
            "patchType": "noise" if patch_type else "wavetable",
        })

    enum_lines = [
        "    MM_PATCH_MUSIC_SQUARE25 = 0",
        "    MM_PATCH_MUSIC_SQUARE50 = 1",
        "    MM_PATCH_MUSIC_SQUARE75 = 2",
        "    MM_PATCH_MUSIC_WAVE = 3",
        "    MM_PATCH_MUSIC_NOISE_LOW = 4",
        "    MM_PATCH_MUSIC_NOISE_MID = 5",
        "    MM_PATCH_MUSIC_NOISE_UPPER_MID = 6",
        "    MM_PATCH_MUSIC_NOISE_HIGH = 7",
        "    MM_PATCH_MUSIC_NOISE_SHORT = 8",
        "    MM_PATCH_MUSIC_NOISE_METALLIC = 9",
    ]
    enum_lines.extend("    %s = %d" % (name, SFX_PATCH_BASE + index)
                      for index, name in enumerate(enum_names))
    enum_lines.append("    MM_PATCH_COUNT = %d" %
                      (SFX_PATCH_BASE + len(enum_names)))
    text = """/* Generated by tools/convert_audio.py from Game Boy APU observations. */
#ifndef MOLE_AUDIO_PATCHES_INC
#define MOLE_AUDIO_PATCHES_INC

typedef enum {
%s
} MoleAudioPatch;

%s

static const Patch mole_audio_patches[] PROGMEM = {
%s
};

#endif
""" % (",\n".join(enum_lines), "\n\n".join(arrays), ",\n".join(table))
    output.write_text(text, encoding="utf-8")
    return report


def main() -> int:
    if len(sys.argv) != 3:
        print("usage: convert_audio.py CAPTURE_DIR PROJECT_DIR", file=sys.stderr)
        return 2
    capture_dir = Path(sys.argv[1])
    project_dir = Path(sys.argv[2])
    midi_dir = project_dir / "audio" / "midi"
    midi_dir.mkdir(parents=True, exist_ok=True)
    (project_dir / "data").mkdir(parents=True, exist_ok=True)

    manifest = load_json(capture_dir / "manifest.json")
    music_report = []
    converted_music = {}
    for name in manifest["music"]:
        capture = load_json(capture_dir / "music" / (name + ".json"))
        item_report, events = convert_music(capture, midi_dir / (name + ".mid"))
        music_report.append(item_report)
        converted_music[name] = (events, item_report)
    subprocess.run(
        [sys.executable, str(project_dir / "tools" / "build_native_flash_music.py"),
         str(project_dir)], check=True)
    native_report = load_json(project_dir / "audio" / "native_music_report.json")
    native_sizes = {
        item["source"].removesuffix(".mid"): item["nativeStreamBytes"]
        for item in native_report["songs"]
    }
    effects = [load_json(capture_dir / "sfx" / (name + ".json"))
               for name in manifest["effects"]]
    effect_report = emit_patches(effects, project_dir / "data" /
                                 "mole_audio_patches.inc")
    report = {
        "source": "deterministic Game Boy APU register/state observations",
        "frameRate": FRAME_RATE,
        "midiFormat": 0,
        "midiTracksPerFile": 1,
        "ticksPerQuarter": TICKS_PER_QUARTER,
        "ticksPerFrame": TICKS_PER_FRAME,
        "nativeMusicStreams": native_sizes,
        "nativeMusicStorage": {
            "file": "data/mole_music_arrays.inc",
            "bytes": native_report["totalNativeStreamBytes"],
            "transport": "bufferless PROGMEM via kernel STREAM player",
            "streamMusicRam": 0,
            "source": "optimized SMF-0 -> midiconv -> mconvert C arrays",
        },
        "music": music_report,
        "effects": effect_report,
    }
    (project_dir / "audio" / "conversion_report.json").write_text(
        json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print("wrote", len(music_report), "SMF-0 files and", len(effect_report),
          "Uzebox patches")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
