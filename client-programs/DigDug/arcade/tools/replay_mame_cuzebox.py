#!/usr/bin/env python3
"""Compare a recorded arcade gameplay segment against the actual AVR port.

Align the first enemy update after opening/READY, independently on each side.
No gameplay state is injected. Controller samples are placed at ArcadeFrame
entry, bypassing the hardware controller's preceding-field sample latency.
Coin, boot, opening presentation and wall-clock alignment are outside this test.
"""
import argparse
import gzip
import hashlib
import json
import re
from pathlib import Path

from capture_mame_inp import STATE_SIZE, decode
from cuzebox_session import launch
from native_scene_oracle import current_descriptors

ROOT = Path(__file__).resolve().parents[2]
NUM, DEN = 23842000, 23624997
ENEMY_OFFSETS = (0, 1, 3, 4, 5, 8, 9, 11, 6, 14, 15)
COMPARISON_COUNTS = dict(player_bytes=7, player_bytes_during_ready=6, enemy_bytes=88,
                         enemy_native_field_checks=104,
                         enemy_turns_and_animation=16, random_bytes=2,
                         terrain_cells=896, score_round_reserves=3,
                         combat_flag_bytes=2, harpoon_timer_counter_when_visible=2)


def pad_from_ports(port):
    directions, buttons = port[5], port[7]
    return ((16 if directions & 1 else 0) | (128 if directions & 2 else 0)
            | (32 if directions & 4 else 0) | (64 if directions & 8 else 0)
            | (256 if buttons & 1 else 0))


def verify_equivalent_inputs(source, target, rows, delay, transitions):
    """Verify an existing port execution consumed exactly the new INP inputs.

    The capture used first-sample hold. Every logical tick in a field must
    have the same target input as that actual sampled source input. DIPs,
    coins, Start, P2 and service inputs cannot change. No state is an input
    to this equivalence proof.
    """
    assert len(source) == len(target)
    for before, after in zip(source, target):
        for i, (a, b) in enumerate(zip(before, after)):
            mask = 15 if i == 5 else 1 if i == 7 else 0
            assert not (a ^ b) & ~mask, 'Non-P1 input changed'
    first = rows[0]['first_native_frame']
    assert source[:first-delay] == target[:first-delay], 'Startup inputs changed'
    ticks_checked = 0
    for row in rows:
        start, count = row['first_native_frame'], row['ticks']
        actual = pad_from_ports(source[start-delay])
        assert all(pad_from_ports(target[start+k-delay]) == actual for k in range(count)), f'Consumed input differs at native frame {start}'
        ticks_checked += count
    for event in transitions:
        start = event['to_native_frame']
        assert all(pad_from_ports(target[i]) == 0 for i in range(start-4, start)), 'READY input history differs'
    return ticks_checked


def game_over_entry(got, m):
    """Both engines must reach Game Over together, before actor RAM is reused."""
    port_over = got['arcade_life'][0] >= 6
    native_over = bool(m[0x402] & 16)
    if not port_over and not native_over:
        return None
    assert port_over and native_over, 'Game Over entry timing differs'
    assert got['arcade_life'][1] == m[0x61e], 'Game Over entry timer differs'
    assert got['arcade_life'][2] == m[0x40a] == 0, 'Game Over reserves differ'
    score = sum(((v >> 4)*10+(v & 15))*100**i for i,v in enumerate(m[0x414:0x417]))
    return dict(round=m[0x40d], score=score, reserves=0, timer=m[0x61e])


def compare_gameover_tail(got, m, text_base):
    """Compare CPU0 Game Over control/text after it reuses ordinary actor RAM."""
    errors = []
    def compare(name, actual, expected):
        if actual != expected:
            errors.append(dict(field=name, actual=actual, expected=expected))
    compare('gameover_phase', got['arcade_life'][0] in (6, 7), bool(m[0x402] & 16))
    compare('gameover_timer', got['arcade_life'][1], m[0x61e])
    compare('gameover_reserves', got['arcade_life'][2], m[0x40a])
    # Presence requires all four native code/color/coordinate pairs. The
    # entry frame can retain other overlays at $98F0, so nonzero is insufficient.
    words = (m[0x1870:0x1878] == bytes.fromhex('680c710c700c6f0c')
             and m[0x18f0:0x18f8] == bytes.fromhex('9198819869985998'))
    expected = sorted([[72+n*8, 168, text_base+glyph, 64]
                       for n, glyph in enumerate((3, 0, 4, 2, 255, 5, 7, 2, 6)) if glyph != 255]) if words else []
    compare('gameover_word_descriptors', got['gameover_words'], expected)
    return errors


def compare_checkpoint(got, m, tile_codes):
    g, enemies = got['arcade_game_state'], got['arcade_enemies']
    errors = []
    def compare(name, actual, expected):
        if actual != expected:
            errors.append(dict(field=name, actual=actual, expected=expected))
    # Native direction bytes also contain CPU1 task flags. Bits 1/5 in
    # $8401 are frontend task state, outside the compact player model.
    # The port reuses G_ANIM for the visible sprite through death,
    # post-death and restaging; the native walk counter stays separate.
    death_sprite = bool(g[5] & 128 or g[24] & 1 or got['arcade_life'][0] in (1, 2, 3))
    for index, address, mask in ((0, 0x98a2, 255), (1, 0x98a3, 255),
                                 (2, 0x85ae, 7), (3, 0x85af, 7),
                                 (4, 0x85b3, 255), (5, 0x8401, 0xdd),
                                 (6, 0x9822 if death_sprite else 0x85b2, 255)):
        if index == 6 and not death_sprite and got['arcade_life'][0] in (4, 5):
            continue  # READY freezes movement; native retains its old walk counter.
        compare(f'player[{index}]', g[index] & mask, m[address - 0x8000] & mask)
    for slot in range(8):
        e = enemies[slot * 11:(slot + 1) * 11]
        for index, offset in enumerate(ENEMY_OFFSETS):
            actual = e[index]
            if index == 2:
                actual &= 248
            elif index == 5:
                actual = e[2] & 3
            compare(f'enemy[{slot}][{index}]', actual, m[0x525 + slot * 16 + offset])
        compare(f'enemy_turn[{slot}]', g[37 + slot], m[0x64b + slot])
        compare(f'enemy_animation[{slot}]', g[45 + slot], m[0x52f + slot * 16])
        compare(f'enemy_flags2[{slot}]', e[5], m[0x527 + slot * 16])
        compare(f'enemy_deflation_pause[{slot}]', bool(e[2] & 4), bool(m[0x532 + slot * 16] & 2))
    compare('random_lo', g[25], m[0x5f4])
    compare('random_hi', g[26], m[0x5f5])
    compare('round', g[7], m[0x40d])
    compare('reserves', got['arcade_life'][2], m[0x40a])
    score = (g[9] + 256 * g[10] + (65536 if g[53] & 4 else 0)) * 10
    expected_score = sum(((v >> 4) * 10 + (v & 15)) * 100**i
                         for i, v in enumerate(m[0x414:0x417]))
    compare('score', score, expected_score)
    if 'arcade_fruit' in got:
        compare('shared_score_popup_busy', bool(got['arcade_fruit'][4] & 68), bool(m[0x18f7]))
    combat = g[23]
    compare('combat_flags3', (4 if combat & 2 else 0) | (8 if combat & 4 else 0), m[0x403] & 12)
    compare('combat_flags4', (4 if combat & 8 else 0) | (64 if combat & 16 else 0), m[0x404] & 68)
    if g[53] & 8:
        compare('harpoon_timer', g[20], m[0x63e])
        compare('harpoon_counter', g[22], m[0x641])
    # All 896 main playfield cells; HUD artwork is outside this scope.
    for address in range(0x8040, 0x83c0):
        cell = (2 + (address & 31)) * 28 + 29 - ((address - 0x8000) >> 5)
        compare(f'terrain[{address:04x}]', tile_codes[got['vram'][cell] & 127], m[address - 0x8000])
    return errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reference', type=Path, default=ROOT / 'arcade/generated/mame-digdug-test')
    parser.add_argument('--movie', type=Path, default=ROOT / 'assets/digdug-test.inp')
    parser.add_argument('--elf', type=Path, default=ROOT / 'default/DIGDUG-ARCADE-128K.elf')
    parser.add_argument('--emulator', type=Path, default=Path('/home/datastream/dev/cuzebox-ex/cuzebox'))
    parser.add_argument('--ticks', type=int, default=1000)
    parser.add_argument('--keep-going', action='store_true', help='Capture the whole segment despite state differences')
    parser.add_argument('--round-anchors', action='store_true', help='Re-align each round at READY expiry; exclude round-load/audio/READY intervals')
    parser.add_argument('--trace-round-transitions',action='store_true',help='Capture excluded transition states for a separate timing audit; does not expand verified scope')
    parser.add_argument('--sample-first', action='store_true', help='Capture first-sample policy at collisions; cannot pass until a matching MAME reference is recaptured')
    parser.add_argument('--gameplay-only', action='store_true', help='Finish at jointly verified Game Over entry; exclude post-game presentation')
    parser.add_argument('--gameover-tail', action='store_true', help='Also compare Game Over timer and native word presence; exclude reused actor RAM after entry')
    parser.add_argument('--analyze-trace', type=Path, help='Recompare a saved trace without running the emulator')
    parser.add_argument('--trace-source-movie', type=Path, help='Prove input equivalence when reanalyzing a trace against a newly sampled movie')
    parser.add_argument('--input-delay', type=int, default=1)
    parser.add_argument('--output', type=Path, default=ROOT / 'arcade/generated/mame-digdug-test/cuzebox-replay.json')
    args = parser.parse_args()
    assert not args.trace_round_transitions or (args.round_anchors and not args.analyze_trace), 'Transition diagnostics require a fresh capture with round anchors'
    assert not (args.gameover_tail and args.gameplay_only), 'Choose gameplay-only or Game Over tail scope'
    args.output.parent.mkdir(parents=True, exist_ok=True)
    report, movie = decode(args.movie.resolve())
    manifest = json.loads((args.reference / 'inspection.json').read_text())
    assert report['source_sha256'] == manifest['source_sha256']
    assert manifest['reference_playback_verified'] and manifest['deterministic_passes'] >= 2
    if report['dip_bytes'] != [dict(DSWA=0x99, DSWB=0x24)]:
        raise ValueError('This replay currently supports the port default DIP setup: SWA=0x99, SWB=0x24')
    raw = gzip.decompress((args.reference / 'reference-ram.bin.gz').read_bytes())
    assert hashlib.sha256(raw).hexdigest() == manifest['reference_ram_sha256']
    inputs = [run['ports'] for run in movie['runs'] for _ in range(run['frames'])]
    def ram(frame):
        return raw[frame * STATE_SIZE + 16:(frame + 1) * STATE_SIZE]
    # First actual enemy update, after entering a real one-player game.
    # This milestone is found from the recording, not a tuned numeric offset.
    start_input = report['first_pressed_frame']['Start 1']
    native_anchor = next(i for i in range(start_input + 1, report['frames'])
                         if ram(i)[0x400] == 0xf8 and ram(i)[0x40d] == 1
                         and ram(i)[0x525:0x5a5] != ram(i - 1)[0x525:0x5a5]
                         and ram(i)[0x98a2 - 0x8000:0x98a4 - 0x8000] == b'\x71\x80')
    # Actor initialization changes the same bytes, but happens while the player
    # is entering from the surface. Require the center position above.
    assert args.ticks > 0 and native_anchor + args.ticks <= report['frames']
    assert 0 <= args.input_delay <= native_anchor
    def pad(frame):
        return pad_from_ports(inputs[frame])
    result = dict(source_sha256=report['source_sha256'], reference_ram_sha256=manifest['reference_ram_sha256'],
                  elf_sha256=hashlib.sha256(args.elf.read_bytes()).hexdigest(),
                  emulator_sha256=hashlib.sha256(args.emulator.read_bytes()).hexdigest(),
                  native_anchor_frame=native_anchor, input_delay_ticks=args.input_delay,
                  requested_native_ticks=args.ticks, passed=False, full_movie_parity_verified=False,
                  scope='gameplay from first enemy update; sampled joypad injected, no gameplay state injected',
                  excluded_scope=['boot/coin/opening wall-clock alignment', 'controller scan timing',
                                  'HUD artwork', 'video/audio waveform parity'],
                  player_direction_mask=7, player_flags_mask=0xdd,
                  animation_mapping='native 0x85b2 while walking, native 0x9822 through death/restage; frozen READY animation excluded')
    if args.gameplay_only:
        result['excluded_scope'].append('post-Game Over presentation and actor-buffer reuse')
    if args.gameover_tail:
        result['scope'] += '; Game Over timer and word descriptors through recording end'
        result['excluded_scope'].append('post-Game Over reused actor state, high-score/continue cleanup and waveform parity')
        result['gameover_text_base'] = int(re.search(r'#define ARCADE_TEXT_BASE (\d+)u', (ROOT/'arcade/generated/game_assets.inc').read_text())[1])
    round_anchors = {}
    if args.round_anchors:
        for n in range(start_input + 1, report['frames']):
            m = ram(n)
            if (m[0x400] == 0xf8 and m[0x423] == 0 and m[0x5d5] == 0
                    and m[0x18a2:0x18a4] == b'\x71\x80'
                    and m[0x525:0x5a5] != ram(n - 1)[0x525:0x5a5]):
                round_anchors.setdefault(m[0x40d], n)
        assert round_anchors.get(1) == native_anchor
        result['round_anchors'] = round_anchors
        result['excluded_scope'].append('round-clear audio, stage loading and next-round READY interval')
    if args.analyze_trace:
        assert not args.gameover_tail, 'Game Over tail requires a fresh port execution'
        encoded = args.analyze_trace.read_bytes()
        trace = json.loads(gzip.decompress(encoded))
        saved = trace['result']
        for key in ('elf_sha256', 'emulator_sha256',
                    'native_anchor_frame', 'input_delay_ticks'):
            assert saved[key] == result[key], f'Trace metadata mismatch: {key}'
        equivalent_ticks = None
        if args.trace_source_movie:
            source_report, source_movie = decode(args.trace_source_movie)
            assert source_report['source_sha256'] == saved['source_sha256']
            source_inputs = [r['ports'] for r in source_movie['runs'] for _ in range(r['frames'])]
            equivalent_ticks = verify_equivalent_inputs(source_inputs, inputs, trace['rows'],
                                                        args.input_delay, saved.get('round_transitions', []))
        else:
            for key in ('source_sha256', 'reference_ram_sha256'):
                assert saved[key] == result[key], f'Trace metadata mismatch: {key}'
        target_metadata = result
        result = saved.copy()
        if args.gameplay_only:
            result['excluded_scope'] = [*result['excluded_scope'], 'post-Game Over presentation and actor-buffer reuse']
        if equivalent_ticks is not None:
            result.update(captured_input_source_sha256=saved['source_sha256'],
                          captured_reference_ram_sha256=saved['reference_ram_sha256'],
                          source_sha256=target_metadata['source_sha256'],
                          reference_ram_sha256=target_metadata['reference_ram_sha256'],
                          input_equivalence_verified=True, equivalent_input_ticks=equivalent_ticks,
                          captured_sampling_overrides=saved.get('sampling_overrides', []), sampling_overrides=[])
        failures = []
        previous_frame = native_anchor - 1
        checked_ticks = 0
        compared_ticks = compared_fields = 0
        terminal = None
        assert len(trace['rows']) == saved['port_fields']
        for row in trace['rows']:
            frame = row['native_frame']
            first = row.get('first_native_frame', previous_frame + 1)
            ticks = row.get('ticks', frame - previous_frame)
            assert ticks in (1, 2) and frame == first + ticks - 1
            if first != previous_frame + 1:
                assert any(e['from_native_frame'] == previous_frame and e['to_native_frame'] == first
                           for e in saved.get('round_transitions', [])), 'Undeclared reference gap'
            checked_ticks += ticks
            previous_frame = frame
            if terminal is None:
                m = ram(frame)
                errors = compare_checkpoint(row['state'], m, trace['tile_codes'])
                compared_ticks += ticks
                compared_fields += 1
                if errors:
                    failures.append(dict(kind='state', native_frame=frame, errors=errors))
                if args.gameplay_only:
                    entry = game_over_entry(row['state'], m)
                    if entry is not None:
                        terminal = dict(native_frame=frame, **entry)
        assert checked_ticks == saved['native_ticks']
        assert previous_frame == saved.get('reference_last_frame', native_anchor + saved['native_ticks'] - 1)
        for event in saved.get('round_transitions', []):
            m = ram(event['to_native_frame'])
            assert m[0x40d] == event['round_to'] and m[0x423] == 0 and m[0x5d5] == 0
            assert m[0x18a2:0x18a4] == b'\x71\x80', 'Native round anchor changed'
        collision = saved['first_mismatch'] if equivalent_ticks is None and saved['first_mismatch'] and saved['first_mismatch']['kind'] == 'input_sampling_collision' else None
        result.update(first_mismatch=failures[0] if failures else collision,
                      state_mismatch_checkpoints=len(failures),
                      passed=not failures and collision is None and not result.get('sampling_overrides')
                             and (previous_frame >= native_anchor + saved['requested_native_ticks'] - 1 or terminal is not None)
                             and not saved['producer_overruns'] and not saved['sound_underruns'],
                      analyzed_trace_sha256=hashlib.sha256(encoded).hexdigest())
        result['compared_per_checkpoint'] = COMPARISON_COUNTS
        result.update(compared_native_ticks=compared_ticks, compared_port_fields=compared_fields,
                      gameplay_complete=terminal is not None, terminal_state=terminal,
                      comparison_last_frame=terminal['native_frame'] if terminal else previous_frame,
                      post_gameplay_uncompared_native_frames=previous_frame-terminal['native_frame'] if terminal else 0)
        if trace['rows'] and 'arcade_fruit' in trace['rows'][0]['state']:
            result['compared_per_checkpoint'] = {**COMPARISON_COUNTS, 'shared_score_popup_busy': 1}
        result['analysis_script_sha256'] = hashlib.sha256(Path(__file__).read_bytes()).hexdigest()
        args.output.write_text(json.dumps(result, indent=2) + '\n')
        print(json.dumps(result, indent=2), flush=True)
        raise SystemExit(0 if result['passed'] else 1)
    trace_rows = []
    state_mismatches = 0
    completed = 0
    fields = 0
    doubles = 0
    mismatch = None
    cursor = native_anchor
    transitions = []
    transition = None
    transition_states=[]
    overrides = []
    terminal = None
    tail_fields = tail_ticks = 0
    with launch(args.emulator, args.elf.with_suffix('.uze'), args.elf) as s:
        tile_codes = s.read('FLASH', s.symbols['arcade_tile_codes'], 128)
        s.mark_stack()
        s.boot_to_title()
        s.run_to('ArcadeFrame')
        s.write('joypad1_status_lo', [8, 0])
        s.write('arcade_old_pad', [0, 0])
        s.step_out()
        # Advance opening in blocks, then approach READY expiry one field at a time.
        s.frames(350)
        for waited in range(800):
            s.run_to('ArcadeFrame')
            life = s.memory('arcade_life', 4)
            if life[0] == 5 and life[1] == 0 and s.memory('arcade_intro') == [0]:
                break
            s.write('joypad1_status_lo', [0, 0])
            s.step_out()
        else:
            raise AssertionError('Port did not reach READY expiry')
        result['ready_search_fields'] = waited
        while cursor < native_anchor + args.ticks:
            if args.round_anchors:
                context = s.read_many([('arcade_game_state', 54), ('arcade_progress', 4),
                                       ('arcade_life', 4), ('arcade_load_state', 1), ('arcade_intro', 1)])
                before = context['arcade_game_state']
                if transition is None and context['arcade_progress'][0] & 32:
                    next_round = before[7] + 1
                    if next_round not in round_anchors:
                        raise AssertionError(f'No native READY anchor for round {next_round}')
                    target = round_anchors[next_round]
                    assert all(pad(i) == 0 for i in range(target - 4, target)), 'Round anchoring currently requires neutral input before READY expiry'
                    transition = dict(round_from=before[7], round_to=next_round,
                                      from_native_frame=cursor-1, to_native_frame=target,
                                      excluded_port_fields=0)
                if transition is not None:
                    if args.trace_round_transitions:
                        detail=s.read_many([('arcade_sound_ram',21),('arcade_world_frame',2),('arcade_popup',5),('arcade_rock_popup',3)])
                        transition_states.append(dict(port_field=transition['excluded_port_fields'],round_from=transition['round_from'],round_to=transition['round_to'],**context,**detail))
                    if (before[7] == transition['round_to'] and context['arcade_load_state'] == [0]
                            and context['arcade_life'][:2] == [5, 0] and context['arcade_intro'] == [0]):
                        cursor = transition['to_native_frame']
                        transitions.append(transition)
                        print('Round re-anchor: '+json.dumps(transition), flush=True)
                        transition = None
                    else:
                        assert transition['excluded_port_fields'] < 1200, 'Round transition did not reach READY expiry'
                        s.write('joypad1_status_lo', [0, 0])
                        s.step_out()
                        transition['excluded_port_fields'] += 1
                        s.run_to('ArcadeFrame')
                        continue
            else:
                before = s.memory('arcade_game_state', 54)
            remainder = int.from_bytes(bytes(before[13:17]), 'little')
            ticks = 1 + (remainder + NUM - DEN >= DEN)
            native_frame = cursor
            assert native_frame+ticks <= report['frames'], 'Recording ends inside a double-tick field; request one fewer native tick'
            sampled = [pad(native_frame + k - args.input_delay) for k in range(ticks)]
            if len(set(sampled)) != 1:
                collision = dict(kind='input_sampling_collision', native_frame=native_frame,
                                samples=sampled, note='Two native inputs need different samples within one Uzebox field')
                if args.sample_first:
                    overrides.append(collision)
                else:
                    mismatch = collision
                    break
            s.write('joypad1_status_lo', [sampled[0] & 255, sampled[0] >> 8])
            s.step_out()
            completed += ticks
            cursor += ticks
            fields += 1
            doubles += ticks - 1
            m = ram(cursor - 1)
            got = s.read_many([('arcade_game_state', 54), ('arcade_enemies', 88), ('arcade_life', 4), ('arcade_fruit', 5), ('vram', 1008)])
            if args.gameover_tail:
                got['gameover_words'] = []
            if args.gameover_tail and got['arcade_life'][0] >= 6:
                descriptors = current_descriptors(s)
                count = len(descriptors)//4
                base = result['gameover_text_base']
                got['gameover_words'] = sorted([[descriptors[n], descriptors[n+1]+(256 if descriptors[n+3]&8 else 0), descriptors[n+2], descriptors[n+3]]
                                                for n in range(0, count*4, 4)
                                                if base <= descriptors[n+2] < base+9 and descriptors[n+3]&192 == 64])
            trace_rows.append(dict(first_native_frame=native_frame, ticks=ticks, native_frame=cursor - 1, state=got))
            if args.gameover_tail and terminal is not None:
                errors = compare_gameover_tail(got, m, result['gameover_text_base'])
                tail_fields += 1
                tail_ticks += ticks
            else:
                errors = compare_checkpoint(got, m, tile_codes)
                if args.gameover_tail:
                    entry = game_over_entry(got, m)
                    if entry is not None:
                        terminal = dict(native_frame=cursor-1, **entry)
                        errors += compare_gameover_tail(got, m, result['gameover_text_base'])
            if errors:
                state_mismatches += 1
                if mismatch is None:
                    mismatch = dict(kind='state', native_frame=cursor - 1,
                                    port_fields=fields, native_ticks=completed, errors=errors)
                    print('First mismatch: '+json.dumps(mismatch),flush=True)
                    s.snapshot(args.output.with_suffix('.failure-sram.json'))
                if not args.keep_going:
                    break
            if args.gameplay_only:
                entry = game_over_entry(got, m)
                if entry is not None:
                    terminal = dict(native_frame=cursor-1, **entry)
                    break
            if fields % 100 == 0:
                print(f'Traced through native frame {cursor - 1}: {fields} port fields / {completed} ticks', flush=True)
            s.run_to('ArcadeFrame')
        result.update(port_fields=fields, native_ticks=completed, double_tick_fields=doubles,
                      first_mismatch=mismatch, state_mismatch_checkpoints=state_mismatches,
                      passed=mismatch is None and not overrides,
                      reference_last_frame=cursor-1, sampling_overrides=overrides, round_transitions=transitions,
                      compared_native_ticks=completed, compared_port_fields=fields,
                      comparison_last_frame=cursor-1, gameplay_complete=terminal is not None, terminal_state=terminal,
                      producer_overruns=s.memory('arcade_overruns')[0],
                      sound_underruns=s.memory('namco_underruns')[0], **s.stack_usage())
        if args.gameover_tail:
            result.update(gameover_entry_presentation_checked=terminal is not None, gameover_tail_fields=tail_fields, gameover_tail_ticks=tail_ticks,
                          gameplay_native_ticks=completed-tail_ticks, gameplay_port_fields=fields-tail_fields)
            result['passed'] &= terminal is not None and tail_fields > 0
        result['passed'] &= not result['producer_overruns'] and not result['sound_underruns']
        result['compared_per_checkpoint'] = COMPARISON_COUNTS
    if args.trace_round_transitions:
        transition_path=args.output.with_suffix('.transitions.json.gz')
        transition_path.write_bytes(gzip.compress(json.dumps(dict(elf_sha256=result['elf_sha256'],source_sha256=result['source_sha256'],reference_ram_sha256=result['reference_ram_sha256'],scope='Diagnostic states within excluded intervals; no transition parity claimed',rows=transition_states),separators=(',',':')).encode(),mtime=0))
        result['transition_state_trace_sha256']=hashlib.sha256(transition_path.read_bytes()).hexdigest()
        result['transition_state_samples']=len(transition_states)
    trace_path = args.output.with_suffix('.trace.json.gz')
    trace_path.write_bytes(gzip.compress(json.dumps(dict(result=result, rows=trace_rows, tile_codes=tile_codes), separators=(',', ':')).encode(), mtime=0))
    result['trace_sha256'] = hashlib.sha256(trace_path.read_bytes()).hexdigest()
    args.output.write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result, indent=2), flush=True)
    if not result['passed']:
        raise SystemExit(1)


if __name__ == '__main__':
    main()
