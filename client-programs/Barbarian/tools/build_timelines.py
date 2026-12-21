"""Replace straight timed animation ladders with compact flash timelines.

The legacy input/AI/collision template comes from tests/reference. Fighter
state bodies are replaced from the authoritative remake, then compacted.
Unsupported timeline actions remain C; the source translator rejects unknown
source syntax. The source coverage manifest distinguishes these work areas.
Run from WSL: python3 tools/build_timelines.py
"""
from pathlib import Path
import re
import sys
from collections import Counter
import json
import hashlib
from amiga_timings import restore_timings
from amiga_attacks import restore_attacks
from amiga_rom_attacks import restore_rom_attack_timings
from amiga_rom_gameplay import restore_rom_gameplay
from amiga_contacts import restore_contacts
from amiga_round import round_reset, restore_intro, restore_rom_round_timer
from amiga_ending import restore_ending

ROOT = Path(__file__).resolve().parents[1]
FILES = ('pre_a', 'post_a_pre_b', 'post_b')
header = (ROOT / 'Barbarian.h').read_text()
byte_fields = set(re.findall(r'\bs8\s+(\w+)\s*;', header))
samples = dict(re.findall(r'#define\s+(\w+)\s+(BARB_SFX_\w+)',
                         (ROOT / 'barbarian_logic_macros_begin.inc').read_text()))
specials = {'GOTOU': 'BT_GOTO', 'temps': 'BT_TIME',
            'reftemps': 'BT_REF_A', 'reftempsB': 'BT_REF_B'}


def emit(path, content):
    if path.exists() and path.read_text() == content:
        return
    if '--check' in sys.argv:
        raise SystemExit(f'Stale generated file: {path.relative_to(ROOT)}; run tools/build_timelines.py')
    path.write_text(content)


def share_sequences(original):
    replacements = 0
    hit = r'''if\s*\(\s*GOTOU\s*==\s*0\s*\)\s*\{\s*choixTOUCHE\s*=\s*choixTOUCHE\s*\+\s*1;\s*\};\s*
    if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*choixTOUCHE\s*>\s*3\s*\)\s*\{\s*choixTOUCHE\s*=\s*1;\s*\};\s*'''
    for n in range(1,4):
        channel=r'(\d+)' if n==1 else r'\1'
        hit+=rf'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*choixTOUCHE\s*==\s*{n}\s*\)\s*\{{\s*Mix_PlayChannel\({channel},\s*BARB_SFX_HIT{n},\s*0\);\s*\}};\s*'
    original,count=re.subn(hit,lambda m:f'if(GOTOU==0)BarbarianHitSound(g,{m[1]});\n',original,flags=re.X)
    replacements+=count
    for sequence, helper in [
        ('''choixCLING = choixCLING + 1;
            if ( choixCLING > 3 ) { choixCLING = 1 ; }
            if ( choixCLING == 1 ) { Mix_PlayChannel(3, cling, 0) ; }
            if ( choixCLING == 2 ) { Mix_PlayChannel(3, cling2, 0) ; }
            if ( choixCLING == 3 ) { Mix_PlayChannel(3, cling3, 0) ; }''', 'BarbarianClashSound'),
        ('''songrogne = songrogne + 1;
            if ( songrogne > 6 ) { songrogne = 0 ; }
            if ( songrogne == 3 ) { Mix_PlayChannel(3, grogne1, 0) ; }
            if ( songrogne == 6 ) { Mix_PlayChannel(3, grogne2, 0) ; }''', 'BarbarianGruntSound'),
    ]:
        tokens = re.findall(r'\w+|[^\w\s]', sequence)
        match_sequence = r'\s*'.join(re.escape(t) for t in tokens)
        original, count = re.subn(match_sequence, helper + '(g);', original)
        replacements += count
    for side in 'AB':
        player = int(side == 'B')
        columns = [rf'x{part}{side}\s*=\s*x{side}(\s*\+\s*4)?' for part in 'FTMG']
        def body_x(match):
            mask = sum(1 << n for n in range(4) if match[n+1])
            return f'BarbarianBodyX(g, {player}U, {mask}U)'
        # Require the final expression to end here, not x+4+something.
        original, count = re.subn(r'\s*[,;]\s*'.join(columns) + r'(?=\s*[,;])', body_x, original)
        replacements += count
        rows = [rf'y{part}{side}\s*=\s*{y}' for part, y in zip('FTMG', (15,16,18,20))]
        original, count = re.subn(r'\s*[,;]\s*'.join(rows) + r'(?=\s*[,;])',
                                  f'BarbarianBodyY(g, {player}U)', original)
        replacements += count
    return original, replacements


def field(name):
    if name in specials:
        return specials[name]
    if name in byte_fields:
        return f'offsetof(BarbarianState, {name})'
    raise ValueError(name)


def actions(body):
    result = []
    # Sound calls contain commas; tokenize them before assignment separators.
    body = re.sub(r'Mix_PlayChannel\(\s*(-?\d+)\s*,\s*(\w+)\s*,\s*0\s*\)',
                  r'SOUND_\1_\2', body)
    body = re.sub(r'BarbarianBodyX\(g, (\d+)U, (\d+)U\)', r'BODY_X_\1_\2', body)
    body = re.sub(r'BarbarianBodyY\(g, (\d+)U\)', r'BODY_Y_\1', body)
    for statement in re.split(r'[,;]', body):
        statement = statement.strip()
        if not statement:
            continue
        box = re.fullmatch(r'BODY_X_(\d+)_(\d+)', statement)
        if box:
            result.append(('BT_BODY_X', box[1], box[2]))
            continue
        box = re.fullmatch(r'BODY_Y_(\d+)', statement)
        if box:
            result.append(('BT_BODY_Y', box[1], '0'))
            continue
        helper = re.fullmatch(r'Barbarian(Clash|Grunt)Sound\(g\)', statement)
        if helper:
            result.append(('BT_' + helper[1].upper(), 'BT_ZERO', '0'))
            continue
        sound = re.fullmatch(r'SOUND_(-?\d+)_(\w+)', statement)
        if sound:
            sample=samples.get(sound[2],sound[2])
            if not sample.startswith('BARB_SFX_'): raise ValueError(sample)
            result.append(('BT_SOUND', sample, sound[1]))
            continue
        assignment = re.fullmatch(r'(\w+)\s*=\s*(\w+|[-+]?\d+)\s*(?:([+-])\s*(\d+))?', statement)
        if not assignment:
            raise ValueError(statement)
        target, source, sign, delta = assignment.groups()
        if target == 'temps':
            raise ValueError('The simulation clock is owned by the caller')
        target = field(target)
        add = int(delta or 0) * (-1 if sign == '-' else 1)
        if re.fullmatch(r'[-+]?\d+', source):
            add += int(source)
            source = 'BT_ZERO'
        else:
            source = field(source)
        if not -128 <= add <= 127:
            raise ValueError(statement)
        result.append((target, source, str(add)))
    if not result or len(result) > 127:
        raise ValueError(body)
    return result


def uncomment(text):
    # Preserve positions for replacing the original text without disturbing C.
    return re.sub(r'/\*.*?\*/|//[^\n]*', lambda m: ' ' * len(m[0]), text, flags=re.S)


def source_corrections(text):
    """Replace translated jump blocks with the source-checked shared handler."""
    clean = uncomment(text)
    edits = []
    for player in 'AB':
        anchor = clean.find(f'BarbarianHandleMove{player}(')
        if anchor < 0: continue
        for state in range(24,32):
            pattern = rf'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*joueur{player}\s*==\s*{state}\s*\)\s*\{{'
            for match in re.compile(pattern).finditer(clean, anchor):
                end = match.end()
                depth = 1
                while depth:
                    depth += (clean[end] == '{') - (clean[end] == '}')
                    end += 1
                reference = 'reftempsB' if player == 'B' else 'reftemps'
                if state == 24:
                    replacement = f'if ( GOTOU == 0 ) {{ BarbarianHandleJump(g, &GOTOU, temps, &{reference}, {int(player=="B")}U); }}'
                elif state == 26:
                    replacement = f'if ( GOTOU == 0 ) {{ BarbarianHandleCrouch(g, &ctx, {int(player=="B")}U); }}'
                else: replacement = ''
                edits.append((match.start(), end, replacement))
    if len(edits) != 16:
        # Eight blocks for one player, or none for the pre-pass.
        if len(edits) not in (0, 8):
            raise ValueError('Unexpected translated jump layout')
    for start, end, replacement in reversed(sorted(edits)):
        text = text[:start] + replacement + text[end:]
    return text


pattern = re.compile(r'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*temps\s*(>=|>)\s*'
                     r'(reftempsB?)\s*(?:\+\s*(\d+))?\s*\)\s*\{([^{}]*)\}\s*;?')


def share_ai(original, sequences):
    clean = uncomment(original)
    step = re.compile(r'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*infocoupB\s*==\s*(\d+)\s*\)\s*\{\s*'
                      r'joueurB\s*=\s*(\d+)\s*,\s*infocoupB\s*=\s*infocoupB\s*\+\s*1\s*,\s*'
                      r'reftempsB\s*=\s*temps\s*,\s*Boccupe\s*=\s*1\s*,\s*GOTOU\s*=\s*24\s*;\s*\}\s*;?')
    end = re.compile(r'\s*if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*infocoupB\s*==\s*(\d+)\s*\)\s*\{\s*'
                     r'levier2\s*=\s*(\d+)\s*,\s*infocoupB\s*=\s*0\s*,\s*GOTOU\s*=\s*20\s*;\s*\}\s*;?')
    groups = []
    for match in step.finditer(clean):
        if groups and not clean[groups[-1][-1].end():match.start()].strip():
            groups[-1].append(match)
        else:
            groups.append([match])
    edits = []
    for group in groups:
        tail = end.match(clean, group[-1].end())
        if not tail or [int(m[1]) for m in group] != list(range(len(group))) or int(tail[1]) != len(group):
            continue
        name = f'barbAiSequence{len(sequences)}'
        sequences.append((name, [len(group), int(tail[2]), *(int(m[2]) for m in group)]))
        edits.append((group[0].start(), tail.end(),
                      f'BarbarianAiSequence(g, &GOTOU, temps, &reftempsB, {name});\n           '))
    for start, stop, call in reversed(edits):
        original = original[:start] + call + original[stop:]
    return original


def share_head_flight(original):
    """Four source head trajectories share timing, with one left-B deadline."""
    clean=uncomment(original)
    starts=list(re.finditer(r'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*temps\s*>\s*reftemps\s*\+\s*125\s*\)',clean))
    if not starts:return original
    assert len(starts)==4
    edits=[]
    for mode,m in enumerate(starts):
        tail=re.search(r'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*temps\s*>=\s*reftemps\s*\)\s*\{[^{}]*\}\s*;?',clean[m.start():])
        assert tail
        end=m.start()+tail.end()
        block=clean[m.start():end]
        # Reject changed source rather than silently dropping a branch.
        assert len(re.findall(r'if\s*\(',block))==20
        side='AB'[mode&1]
        assert len(re.findall(r'xSPRt\s*=\s*x'+side,block))==17
        edits.append((m.start(),end,f'BarbarianHeadFlight(g, &ctx, {mode}U);'))
    for start,end,text in reversed(edits):original=original[:start]+text+original[end:]
    return original


def build():
    reset, ignored = round_reset()
    emit(ROOT / 'data/source-round-reset.inc', reset)
    programs = []
    ai_sequences = []
    outputs = {}
    total_rows = 0
    action_usage = Counter()
    sound_replacements = 0
    timing_audit = []
    restored_attacks = []
    for part in FILES:
        original = (ROOT / f'tests/reference/logic_{part}.inc').read_text()
        original = restore_rom_round_timer(restore_intro(original))
        original = restore_ending(part,original)
        original, restored = restore_attacks(original)
        restored_attacks.extend(restored)
        original, audit = restore_timings(original)
        timing_audit.extend(audit)
        original = source_corrections(original)
        original = restore_contacts(restore_rom_gameplay(restore_rom_attack_timings(original)),compact=True)
        original, count = share_sequences(original)
        sound_replacements += count
        original = share_ai(original, ai_sequences)
        original = share_head_flight(original)
        clean = uncomment(original)
        candidates = []
        for match in pattern.finditer(clean):
            try:
                ops = actions(match[4])
            except (ValueError, KeyError):
                continue
            candidates.append((match, ops))
        groups = []
        for match, ops in candidates:
            if (groups and match[2] == groups[-1][-1][0][2] and
                    not clean[groups[-1][-1][0].end():match.start()].strip(' \t\r\n;')):
                groups[-1].append((match, ops))
            else:
                groups.append([(match, ops)])
        edits = []
        for group in groups:
            if len(group) < 2:
                continue
            name = f'barbTimeline{len(programs)}'
            data = []
            for match, ops in group:
                deadline = int(match[3] or 0)
                if deadline > 32767:
                    raise ValueError(deadline)
                count = len(ops) | (128 if match[1] == '>=' else 0)
                # All current timelines use byte deadlines; reserve 255 for
                # future long deadlines without changing existing records.
                data += ([str(deadline)] if deadline < 255 else ['255', str(deadline & 255), str(deadline >> 8)])
                data += [str(count)]
                for op in ops:
                    action_usage[op] += 1
                    data.append(op)
            data += ['0', '0']  # end marker
            programs.append((name, data))
            total_rows += len(group)
            # Both locals can be mutated by a timeline (original action order).
            call = f'BarbarianTimeline(g, &ctx, {name}, {int(group[0][0][2] == "reftempsB")}U);\n           '
            edits.append((group[0][0].start(), group[-1][0].end(), call))
        for start, end, replacement in reversed(edits):
            original = original[:start] + replacement + original[end:]
        # Optional platform cosmetic hook, once per completed damage branch.
        for side in 'AB':
            for state in (68,70,72,74):
                m=re.search(rf'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*joueur{side}\s*==\s*{state}\s*\)\s*\{{',original)
                if not m:continue
                end=m.end();depth=1
                while depth:
                    depth+=(original[end]=='{')-(original[end]=='}');end+=1
                original=original[:end-1]+f'    BARB_BLADE_HIT({int(side=="B")});\n'+original[end-1:]
        # The exhibition edition keeps the fatal hit/score, using intact-body
        # defeat states instead of decapitation. Default rules remain identical.
        for side in 'AB':
            for state in (80,81):
                old=f'        joueur{side} = {state}; {side}occupe = 1;'
                new=(f'#if BARB_PUBLIC\n'
                     f'        joueur{side} = {state-2}; vie{side} = 0;\n'
                     f'#else\n        joueur{side} = {state};\n#endif\n'
                     f'        {side}occupe = 1;')
                original=original.replace(old,new)
        outputs[part] = original
    pool = [op for op, count in action_usage.most_common(255) if count > 1]
    indices = {op: n for n, op in enumerate(pool)}
    data = ['/* Generated by tools/build_timelines.py. Do not hand edit. */',
            '#if !BARB_SPI_TIMELINES',
            'static const u8 barbTimelineActions[][3] PROGMEM = {']
    data.extend('    {' + ', '.join(op) + '},' for op in pool)
    data.extend(['};','#endif'])
    for name, values in ai_sequences:
        data.append(f'static const u8 {name}[] PROGMEM = {{' + ', '.join(map(str, values)) + '};')
    data.append('#if !BARB_SPI_TIMELINES')
    for name, values in programs:
        packed = []
        for value in values:
            if isinstance(value, tuple):
                packed.extend([str(indices[value])] if value in indices else ['255', *value])
            else:
                packed.append(value)
        data.append(f'static const u8 {name}[] PROGMEM = {{')
        for start in range(0, len(packed), 12):
            data.append('    ' + ', '.join(packed[start:start+12]) + ',')
        data.append('};')
    data.append('#else\n#include "spi-timelines.inc"\n#endif')
    emit(ROOT / 'data/animation-timelines.inc', '\n'.join(data) + '\n')
    for row in timing_audit:
        if 46 <= row['state'] <= 61:
            row['rom_phase_override']='amiga-rom-attack-timing.json'
    emit(ROOT / 'data/source-timing-audit.json', json.dumps(timing_audit, indent=2) + '\n')
    specialized={(player,state) for player in 'AB' for state in range(4,32)}
    original_slots=set(restored_attacks)
    required={(player,state) for player in 'AB' for state in range(83)}
    if original_slots | specialized != required:
        raise ValueError('Incomplete or unexpected original fighter-state coverage')
    coverage=dict(source='reference/amiga-remake/barbarian.c',
                  rom_timing_overrides='data/amiga-rom-attack-timing.json',
                  source_sha256=hashlib.sha256((ROOT/'reference/amiga-remake/barbarian.c').read_bytes()).hexdigest(),
                  logical_fighter_state_slots=len(required),source_blocks=len(restored_attacks),
                  shared_movement_jump_crouch_slots=len(specialized),
                  source_round_reset_assignments=sum(line.strip().startswith('g->') for line in reset.splitlines()),
                  source_reset_unmodeled_fields=ignored,
                  coverage_limit='Original-disk attack/walk cadence overrides the remake timing; fighter states 0..82 and modeled round reset; legacy input, AI, collision and match flow still require source comparison.')
    emit(ROOT / 'data/source-animation-audit.json',json.dumps(coverage,indent=2)+'\n')
    for part, source in outputs.items():
        emit(ROOT / f'barbarian_logic_{part}.inc', source)
    print(f'{total_rows} timed branches in {len(programs)} flash timelines; '
          f'{sum(action_usage.values())} actions, {len(action_usage)} unique, {len(pool)} pooled')
    print(f'{sound_replacements} repeated sound/box setups shared')
    print(f'{len(ai_sequences)} CPU attack cycles table-driven')
    print(f'{sum(row.get("corrected_deadlines",0) for row in timing_audit)} source animation deadlines restored; '
          f'{sum(row["status"]!="matched" for row in timing_audit)} differently shaped handlers pending')
    print(f'{len(restored_attacks)} original animation blocks; {len(required)} fighter state slots covered')


if __name__ == '__main__':
    build()
