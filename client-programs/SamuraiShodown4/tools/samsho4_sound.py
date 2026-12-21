"""Convert the YM2610 samples observed in the arcade combat traces to ADPCM2."""
from collections import defaultdict
from functools import lru_cache
import json
import struct

import numpy as np

from audio_codec import encode_precedent
from samsho4_combat import MOVES, ZANKURO_MOVES, action, trace

STEPS = (16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73,
         80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
         337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166,
         1282, 1411, 1552)
STEP_CHANGE = (-1, -1, -1, -1, 2, 5, 7, 9)
ATTACK_VOICES = {
    "haohmaru": (0x81, 0x82), "genjuro": (0xbf, 0xc0), "kazuki": (0x1c, 0x1d),
    "gaira": (0x8f, 0x90), "amakusa": (0x33, 0x34), "hanzo": (0xa1, 0xa2),
    "nakoruru": (0x96, 0x97),
    "galford": (0xc3, 0xc4), "zankuro": (0x64, 0x65),
    "ukyo": (0x9e, 0x9f), "rimururu": (0x3b, 0x3c),
    "shizumaru": (0xf2, 0xf3), "charlotte": (0xbd, 0xbe),
    "jubei": (0x49, 0x4a), "sogetsu": (0x3b, 0x3c), "kyoshiro": (0x5a, 0x5b),
}
IMPACTS = set(range(0xc0, 0xd0)) | {0xdd}
SWINGS = set(range(0xd3, 0xd9))
RATE = 15180


def decode(data):
    # YM2610 ADPCM-A reads the high nibble first and wraps its 12-bit accumulator.
    pcm = np.empty(len(data) * 2, dtype=np.float32)
    value = step = position = 0
    for byte in data:
        for nibble in (byte >> 4, byte & 15):
            magnitude = nibble & 7
            delta = (2 * magnitude + 1) * STEPS[step] // 8
            value = (value + (-delta if nibble & 8 else delta)) & 4095
            pcm[position] = ((value ^ 2048) - 2048) / 2048
            position += 1
            step = min(48, max(0, step + STEP_CHANGE[magnitude]))
    return pcm


def samples(path, span):
    cases = defaultdict(list)
    for line in path.read_text().splitlines():
        if not line.startswith("sample "):
            continue
        _, frame, command, lane, start, end = line.split()
        elapsed = int(frame) - 2500
        if elapsed >= 0 and int(lane) >= 3:
            case = min(65, elapsed // span)
            cases[case + 1].append((elapsed - case * span, int(command, 16),
                                    int(start, 16), int(end, 16)))
    return cases


def export_sound(directory, roster, roms, slot, out):
    rom = b"".join((roms / f"222-v{i}.v{i}").read_bytes() for i in (1, 2, 3))
    clips = [b""]  # Zero is the runtime's no-effect request.
    ids = {}
    references = {}
    tables = {name: [] for name in ("swing", "swing_delay", "hit", "guard")}
    finish = {name: [] for name in ("defeat", "defeat_delay", "final_defeat", "final_defeat_delay", "victory", "victory_delay")}
    victory_events, victory_offsets, victory_counts = [], [], []
    round_ranges = set()
    for line in (directory / "rounds/sound.txt").read_text().splitlines():
        if line.startswith("sample "):
            _, _, command, lane, start, end = line.split()
            if int(lane) >= 3 and int(command,16) in (0x2a,0x2b,0x2c):
                round_ranges.add((int(start,16),int(end,16)))

    @lru_cache(maxsize=None)
    def sample(start, end):
        if not 0 <= start <= end < len(rom) // 256:
            raise ValueError(f"YM2610 sample outside ROM: {start:#x}..{end:#x}")
        pcm = decode(rom[start * 256:(end + 1) * 256])
        # The 8 MHz YM2610 clocks ADPCM-A every 432 master cycles.
        positions = np.arange(round(len(pcm) * RATE * 432 / 8_000_000)) * (8_000_000 / (RATE * 432))
        pcm = np.interp(positions, np.arange(len(pcm)), pcm)
        pcm -= pcm.mean()
        return pcm

    @lru_cache(maxsize=None)
    def encode_events(key):
        parts=[(round(tick*RATE/59.1856),sample(start,end)) for tick,start,end in key]
        mixed=np.zeros(max(offset+len(pcm) for offset,pcm in parts))
        for offset,pcm in parts:mixed[offset:offset+len(pcm)]+=pcm
        gain=min(0.82/max(np.max(np.abs(mixed)),1e-6),0.15/max(np.sqrt(np.mean(mixed**2)),1e-6))
        mixed[:32]*=np.linspace(0,1,32);mixed[-64:]*=np.linspace(1,0,64)
        raw=np.rint(128+mixed*gain*127).astype(np.uint8).tobytes()
        raw+=b'\x80'*(-len(raw)%8)
        return encode_precedent(raw,2)

    def register(events, origin=None):
        if not events:raise ValueError('Missing arcade sound event')
        first=events[0][0] if origin is None else origin
        key=tuple((max(0,tick-first),start,end) for tick,_,start,end in events)
        if key not in ids:
            ids[key]=len(clips);clips.append(encode_events(key))
            references[ids[key]]=[dict(tick=tick-first,command=command,start=start,end=end) for tick,command,start,end in events]
        return ids[key]

    for name, fighter in roster:
        combat = trace(directory / name)
        arcade = samples(directory / name / "sound.txt", 200 if fighter else 140)
        swing, delay, hit, guard = [], [], [], []
        for i, move in enumerate(ZANKURO_MOVES if fighter == 13 else MOVES):
            whiff = i + 1
            start = next(tick for tick, _, actor, _ in combat[whiff] if tick >= 27 and action(actor) == move)
            voice = ATTACK_VOICES[name][i % 2]
            swing_commands = SWINGS | {"amakusa": {0x51, 0x53, 0xd1}, "zankuro": {0xf9}}.get(name, set())
            events = [e for e in arcade[whiff] if start - 3 <= e[0] <= 65 and e[1] in swing_commands | {voice}]
            if not any(e[1] in swing_commands for e in events):
                events += [e for e in arcade[17 + i] if start - 3 <= e[0] <= 60 and e[1] in swing_commands]
                events.sort()
            swing.append(register(events))
            delay.append(max(0, events[0][0] - start))
            damage = combat[17 + i]
            impact_commands = IMPACTS | ({"shizumaru": {0x62, 0x63, 0x64}, "gaira": {0x5f}}.get(name, set()))
            impacts = [e for e in arcade[17 + i] if e[1] in impact_commands and
                       (e[1] != voice or name == "galford" and e[0] >= start + 5)]
            phases = []
            for previous, row in zip(damage, damage[1:]):
                if row[1] >= previous[1]:
                    continue
                closest = min(impacts, key=lambda e: abs(e[0] - row[0]))
                if name == "ukyo" and i == 0 and abs(closest[0] - row[0]) > 3:
                    # The original cue is masked by Ukyo's effects in the baseline;
                    # the low-health fixture executes the same near A and emits it.
                    closest = next(e for e in arcade[54] if 32 <= e[0] <= 45 and e[1] in IMPACTS)
                    phases.append(register([closest]))
                    continue
                if abs(closest[0] - row[0]) > 3:
                    raise ValueError(f"No matching impact for {name} move {i} at field {row[0]}")
                phases.append(register([closest]))
            if not 1 <= len(phases) <= 4:
                raise ValueError(f"Invalid hit phase count for {name} move {i}")
            hit.append(phases + [phases[-1]] * (4 - len(phases)))
            if i < 12:
                events = [e for e in arcade[33 + i] if e[0] >= start and e[1] in (impact_commands - {voice}) | {0xd9, 0xda}]
                guard.append(register(events[:1]) if events else 0)
        for table, row in zip(tables.values(), (swing, delay, hit, guard)):
            table.append(row)
        knockout = arcade[66]
        death = next(tick for tick, _, _, actor in combat[66] if action(actor) == 0x100)
        defeat = [event for event in knockout if death + 20 <= event[0] <= death + 55]
        finish["defeat"].append(register(defeat))
        finish["defeat_delay"].append(defeat[0][0] - death)
        final_dir=directory/'finishes'/('air' if name=='zankuro' else 'D')/name
        final_rows=trace(final_dir,1)[1]
        deaths=[new[0] for old,new in zip(final_rows,final_rows[1:]) if new[0]>700 and old[1]>0 and new[1]==0]
        if not deaths:final_dir=directory/'finishes'/'C'/name;final_rows=trace(final_dir,1)[1];deaths=[new[0] for old,new in zip(final_rows,final_rows[1:]) if new[0]>700 and old[1]>0 and new[1]==0]
        last=deaths[-1]
        final_events=[e for e in samples(final_dir/'sound.txt',10000)[1] if last+20<=e[0]<=last+55]
        finish['final_defeat'].append(register(final_events))
        finish['final_defeat_delay'].append(final_events[0][0]-last)
        full_victory = trace(directory / "victory" / name, 1)[1]
        win = next(tick for tick, _, actor, _ in full_victory if action(actor) == 0x8a)
        events = samples(directory / "victory" / name / "sound.txt", 10000)[1]
        end = next((e[0] for e in events if e[0] > win and (e[2], e[3]) in round_ranges), win+600)
        victory = [e for e in events if win <= e[0] < end and e[1] not in (0xdf, 0xe0)]
        # Keep the complete original win soundtrack on its own lane,
        # including the quiet intervals between later character samples.
        groups=[victory] if victory else []
        victory_offsets.append(len(victory_events));victory_counts.append(len(groups))
        previous = win
        for group in groups:
            delay = group[0][0] - previous
            if not 0 <= delay <= 255:
                raise ValueError(f"Victory sound delay exceeds a byte: {name}")
            victory_events.append((delay, register(group)))
            previous = group[0][0]
        finish["victory"].append(victory_events[victory_offsets[-1]][1] if groups else 0)
        finish["victory_delay"].append(victory_events[victory_offsets[-1]][0] if groups else 0)
        if fighter == 0:
            common = {
                "JUMP": register([e for e in arcade[45] if e[1] == 0xd1][:1]),
                "LAND": register([e for e in arcade[45] if 55 <= e[0] <= 90 and e[1] == 0xe6][:1]),
                "KO": register([e for e in arcade[66] if 40 <= e[0] <= 65 and e[1] in (0xf6, 0xf7, 0x32)]),
            }

    # The last win uses a different script (0x90), including its own voice.
    for name,_ in roster:
        source=directory/'final-victory'/name
        rows=trace(source,1)[1]
        death=next(n[0] for o,n in zip(rows,rows[1:]) if n[0]>700 and o[1]>0 and n[1]==0)
        win=next(t for t,_,a,b in rows if t>death and action(a) in (0x8a,0x2eb))
        poses=[(t,a) for t,_,a,b in rows if t>=win]
        from samsho4_combat import long
        pointer=long(poses[-1][1],0x4e)
        hold=next(t for t,a in poses if long(a,0x4e)==pointer)
        events=[e for e in samples(source/'sound.txt',10000)[1] if win<=e[0]<hold+90 and e[1] not in (0xdf,0xe0)]
        # A final victory owns its sound lane through the whole script.
        # Preserve all offsets in one composite rather than spending scarce
        # byte-sized sound IDs on each later cue.
        groups=[events] if events else []
        victory_offsets.append(len(victory_events));victory_counts.append(len(groups));previous=win
        for group in groups:
            delay=group[0][0]-previous
            if not 0<=delay<=255:raise ValueError(f'Final victory delay exceeds a byte: {name}')
            victory_events.append((delay,register(group)));previous=group[0][0]

    # New direct moves retain their actual ROM voice/swish timeline and per-hit
    # samples. Earlier direct moves keep their existing IDs and sound behavior.
    from samsho4_special_commands import DIRECT
    special_reference=json.loads((out/'special-reference.json').read_text())
    special_sfx=[];special_sound_base=None;direct_index=0
    for name,_ in roster:
        for move,button,_ in DIRECT.get(name,()):
            if name in {'sogetsu','kyoshiro','shizumaru','charlotte','gaira','zankuro'}:
                if special_sound_base is None:special_sound_base=direct_index
                proof=special_reference[name][f'{move}_{button}']
                source=directory/'specials'/name
                calls=samples(source/'sound.txt',400)
                start,end=proof['start'],proof['start']+proof['frames']
                cast=[e for e in calls[proof['far_case']] if start-2<=e[0]<end]
                cue=register(cast,origin=start)
                rows=trace(source,len(DIRECT[name])*2)[proof['near_case']]
                hits=[n[0] for o,n in zip(rows,rows[1:]) if n[1]<o[1]]
                impacts=[]
                for tick in hits:
                    commands=IMPACTS|({'shizumaru':{0x62,0x63,0x64}}.get(name,set()))
                    events=[e for e in calls[proof['near_case']] if abs(e[0]-tick)<=2 and e[1] in commands]
                    # Exclude the mirror defender's pain voice. Some contacts
                    # (Gaira's final lift) deliberately emit no impact sample.
                    impacts.append(register([min(events,key=lambda e:abs(e[0]-tick))]) if events else 0)
                special_sfx.append([cue]+impacts+[0]*(6-len(impacts)))
            direct_index+=1
    assert special_sound_base is not None and len(special_sfx)==direct_index-special_sound_base

    knockout = samples(directory / "haohmaru/sound.txt", 140)
    common["KO_BOUNCE"] = register([e for e in knockout[66] if e[1] == 0xdf][:1])
    for style,button in (('SLASH','C'),('BLUNT','D')):
        source=directory/'finishes'/button/'haohmaru'
        rows=trace(source,1)[1]
        death=next(n[0] for o,n in zip(rows,rows[1:]) if n[0]>700 and o[1]>0 and n[1]==0)
        common[f'KO_FINAL_{style}']=register([e for e in samples(source/'sound.txt',10000)[1] if death-2<=e[0]<=death+12])
    uppercut = samples(directory / "movement/haohmaru/sound.txt", 140)
    common["UPPERCUT"] = register([e for e in uppercut[7] if 35 <= e[0] <= 44 and e[1] in (0x70, 0x46)])
    for phase, command in enumerate((0xcb, 0xcc)):
        common[f"UPPERCUT_HIT{phase}"] = register([e for e in uppercut[8] if 38 <= e[0] <= 60 and e[1] == command][:1])

    tornado = samples(directory / "tornado/sound.txt", 400)
    common["TORNADO_CAST"] = register([e for e in tornado[1] if e[1] == 0x6f][:1])
    common["TORNADO_RELEASE"] = register([e for e in tornado[1] if e[1] == 0x7f][:1])
    common["TORNADO_HIT"] = register([e for e in tornado[4] if e[1] == 0xa1][:1])
    common["TORNADO_LAND"] = register([e for e in tornado[4] if e[1] == 0xe1][:1])

    calls = {}
    for line in (directory / "rounds/sound.txt").read_text().splitlines():
        if not line.startswith("sample "):
            continue
        _, frame, command, lane, start, end = line.split()
        if int(lane) >= 3:
            calls.setdefault(int(command, 16), [(int(frame), int(command, 16),
                                                 int(start, 16), int(end, 16))])
    for name, command in (("FAIR", 0x28), ("BATTLE1", 0x2a), ("BATTLE2", 0x2b),
                          ("BATTLE3", 0x2c), ("ENGARDE", 0x29)):
        common[name] = register(calls[command])

    # Each loaded matchup gives both controllers a private execution slot.
    # This preserves victim-specific cries without consuming 121 global IDs.
    from samsho4_executions import capture_directory,inspect_capture,EXECUTION_SETUPS
    execution_payload=bytearray();execution_locations={};executions=[[None for _ in roster] for _ in roster]
    for attacker,(name,arcade_id) in enumerate(roster):
        if name not in EXECUTION_SETUPS:continue
        for defender,(victim,victim_id) in enumerate(roster):
            if victim not in EXECUTION_SETUPS:continue
            source=capture_directory(directory,name,victim)
            evidence=inspect_capture(source,arcade_id,victim_id)
            begin,end=evidence['begin'],evidence['end']
            events=[e for e in samples(source/'sound.txt',10000)[1] if begin<=e[0]<end]
            if not events:raise ValueError(f'Missing original execution samples: {name}/{victim}')
            clip=encode_events(tuple((tick-begin,start,finish) for tick,_,start,finish in events))
            if len(clip)%2 or not 2<=len(clip)<=131070:raise ValueError('Invalid execution ADPCM length')
            if clip not in execution_locations:
                execution_locations[clip]=len(execution_payload);execution_payload.extend(clip)
            executions[attacker][defender]=dict(offset=execution_locations[clip],bytes=len(clip),
                fields=end-begin,events=[dict(tick=tick-begin,command=command,start=start,end=finish) for tick,command,start,finish in events])
    (out/'no-contest-sound.bin').write_bytes(execution_payload)
    common['NO_CONTEST0']=len(clips);common['NO_CONTEST1']=len(clips)+1
    clips.extend((b'',b''))
    # Cast descriptors borrow the two finisher slots. Their immutable copies
    # are restored before a No Contest sequence starts; active cursors remain
    # independent. Two additional slots carry simultaneous impact samples.
    common['ACTION_CAST0']=common['NO_CONTEST0'];common['ACTION_HIT0']=len(clips)
    clips.extend((b'',b''))
    # Reuse four descriptor slots for arbitrary new action timelines. Each
    # selected fighter's immutable source descriptors are preloaded alongside
    # its sounds. Existing active ADPCM cursors never depend on these slots.
    system_reference=json.loads((out/'system-action-reference.json').read_text())
    system_effects={};system_payload=bytearray();system_locations={};system_delays=[];system_masks=[]
    for name,_ in roster:
        calls=samples(directory/'system-actions'/name/'sound.txt',400)
        rows=trace(directory/'system-actions'/name,12);entries=[];delays=[]
        for label,proof in system_reference[name].items():
            start,end=proof['start'],proof['start']+proof['frames']
            commands=SWINGS|set(ATTACK_VOICES[name])|({'amakusa':{0x51,0x53,0xd1},'zankuro':{0xf9}}.get(name,set()))
            cast=[e for e in calls[proof['far_case']] if start-2<=e[0]<end and e[1] in commands]
            if not cast:raise ValueError(f'Missing system action sound {name} {label}')
            delays.append(max(0,cast[0][0]-start));groups=[(cast,cast[0][0])]
            for old,row in zip(rows[proof['near_case']],rows[proof['near_case']][1:]):
                if row[1]>=old[1]:continue
                events=[e for e in calls[proof['near_case']] if row[0]-2<=e[0]<=row[0]+8 and e[1] in IMPACTS|({'shizumaru':{0x62,0x63,0x64},'gaira':{0x5f}}.get(name,set()))]
                groups.append(([min(events,key=lambda e:abs(e[0]-row[0]))] if events else [],row[0]))
            cues=[]
            for events,first in groups:
                if not events:cues.append(None);continue
                key=tuple((max(0,t-first),begin,finish) for t,_,begin,finish in events)
                encoded=encode_events(key)
                if encoded not in system_locations:
                    system_locations[encoded]=len(system_payload);system_payload.extend(encoded)
                cues.append(dict(offset=system_locations[encoded],bytes=len(encoded),events=[dict(tick=t-first,command=cmd,start=begin,end=finish) for t,cmd,begin,finish in events]))
            entries.append(dict(name=label,clips=cues+[None]*(7-len(cues))))
        system_effects[name]=entries;system_delays.append(delays)
        system_masks.append([sum(1<<i for i,cue in enumerate(entry['clips']) if cue) for entry in entries])
    (out/'system-sound.bin').write_bytes(system_payload)
    guard_reference=json.loads((out/'guard-break-reference.json').read_text())
    guard_effects={};guard_payload=bytearray();guard_locations={};guard_delays=[]
    for name,_ in roster:
        calls=samples(directory/'guard-breaks'/name/'sound.txt',400);entries=[];delays=[]
        for column,kind in enumerate((1,2,3,4)):
            proof=guard_reference[name][kind];start,end=proof['start'],proof['start']+proof['fields']
            # Enqueue-PC ownership captures distinguish victim DE from caster
            # blade sounds and voices, including the delayed character grunts.
            commands={0xde} if kind>=3 else SWINGS|set(ATTACK_VOICES[name])|{0xc5,0xdc}
            events=[e for e in calls[proof['case']] if start-1<=e[0]<end and e[1] in commands]
            if not events:raise ValueError(f'Missing guard-break sound {name} {kind}')
            first=max(start,events[0][0]);delays.append(first-start)
            key=tuple((max(0,t-first),begin,finish) for t,_,begin,finish in events)
            encoded=encode_events(key)
            if encoded not in guard_locations:
                guard_locations[encoded]=len(guard_payload);guard_payload.extend(encoded)
            entries.append(dict(offset=guard_locations[encoded],bytes=len(encoded),delay=first-start,
                events=[dict(tick=t-start,command=cmd,start=begin,end=finish) for t,cmd,begin,finish in events]))
        # Failed-grab cues are confirmed by queue ownership and mixed ROM
        # probes; discard the escaping opponent's jump and landing sounds.
        whiff_commands={'ukyo':{0xd5},'kazuki':{0x1a},'sogetsu':{0x41},'shizumaru':{0xf0},'zankuro':{0x62}}
        if name in whiff_commands:
            proof=guard_reference[name][0];start=proof['start']+3
            events=[e for e in calls[proof['case']] if start<=e[0]<proof['start']+proof['fields'] and e[1] in whiff_commands[name]]
            assert events,f'Missing {name} failed-grab cue'
            first=events[0][0];key=tuple((t-first,begin,finish) for t,_,begin,finish in events);encoded=encode_events(key)
            if encoded not in guard_locations:guard_locations[encoded]=len(guard_payload);guard_payload.extend(encoded)
            entries.append(dict(offset=guard_locations[encoded],bytes=len(encoded),delay=first-start,events=[dict(tick=t-start,command=cmd,start=begin,end=finish) for t,cmd,begin,finish in events]))
            delays.append(first-start)
        else:entries.append(None);delays.append(255)
        guard_effects[name]=entries;guard_delays.append(delays)
    (out/'guard-sound.bin').write_bytes(guard_payload)

    from samsho4_down_attack import export_down_sound
    down_effects,down_delays,down_miss_delays=export_down_sound(directory,roster,encode_events,out)

    from samsho4_leaping import export_leap_sound
    leap_effects=export_leap_sound(directory,roster,encode_events,out)

    assert len(victory_counts)==2*len(roster) and all(count==1 for count in victory_counts)
    if len(clips) > 255:
        raise ValueError(f"Arcade sound IDs overflow their byte table: {len(clips)}")
    descriptors = bytearray(len(clips) * 8)
    payload = bytearray()
    for i, clip in enumerate(clips[1:], 1):
        if not clip:continue
        if len(clip) % 2 or not 2 <= len(clip) <= 131070:
            raise ValueError(f"Invalid ADPCM2 effect length for clip {i}")
        struct.pack_into("<IHBB", descriptors, i * 8, slot + len(descriptors) + len(payload),
                         len(clip) // 2, *clip[:2])
        payload.extend(clip)

    header = "".join(f"#define SS4_SOUND_{key} {value}\n" for key, value in common.items())
    header+=f'#define SS4_SPECIAL_SOUND_BASE {special_sound_base}\n'
    header+=f'#define SS4_SYSTEM_SFX_OFFSET {len(clips)*8}\n'
    header+='static const uint8_t ss4_down_sound_delay[] FLASH='+json.dumps(down_delays).replace('[','{').replace(']','}')+';\n'
    header+='static const uint8_t ss4_down_miss_delay[] FLASH='+json.dumps(down_miss_delays).replace('[','{').replace(']','}')+';\n'
    header+='static const uint8_t ss4_guard_sound_delay[][5] FLASH='+json.dumps(guard_delays).replace('[','{').replace(']','}')+';\n'
    header+='static const uint8_t ss4_system_sound_delay[][4] FLASH='+json.dumps(system_delays).replace('[','{').replace(']','}')+';\n'
    header+='static const uint8_t ss4_system_sound_mask[][4] FLASH='+json.dumps(system_masks).replace('[','{').replace(']','}')+';\n'
    header+='static const uint8_t ss4_special_sfx[][7] FLASH='+json.dumps(special_sfx).replace('[','{').replace(']','}')+';\n'
    for name, table in tables.items():
        dimensions = f"[{len(roster)}][{len(table[0])}]" + ("[4]" if name == "hit" else "")
        values = json.dumps(table).replace("[", "{").replace("]", "}")
        header += f"static const uint8_t ss4_{name}_sfx{dimensions} FLASH = {values};\n"
    for name, values in finish.items():
        header += f"static const uint8_t ss4_{name}_sfx[] FLASH = " + json.dumps(values).replace("[", "{").replace("]", "}") + ";\n"
    for name, values in (("victory_offsets", victory_offsets), ("victory_counts", victory_counts),
                         ("victory_events", victory_events)):
        dimensions = "[][2]" if name == "victory_events" else "[]"
        header += f"static const uint8_t ss4_{name}{dimensions} FLASH = " + json.dumps(values).replace("[", "{").replace("]", "}") + ";\n"
    # The original combination, weapon and bare-handed cues.
    from samsho4_combo_sound import export as export_combo_sound
    extra_header,extended_effects=export_combo_sound(directory,roster,encode_events,out)
    header+=extra_header
    (out / "samsho4_sound.h").write_text(header)
    (out / "sound-reference.json").write_text(json.dumps(
        dict(count=len(clips) - 1, effects=references, common=common, finish=finish, executions=executions,extended_effects=extended_effects,
             special_sound_base=special_sound_base,special_sfx=special_sfx,system_effects=system_effects,guard_effects=guard_effects,down_effects=down_effects,leap_effects=leap_effects,
             victory_events=[victory_events[o:o+c] for o,c in zip(victory_offsets,victory_counts)],
             fighters={name: {key: table[i] for key, table in tables.items()}
                       for i, (name, _) in enumerate(roster)}), indent=2) + "\n")
    return bytes(descriptors + payload), len(clips)
