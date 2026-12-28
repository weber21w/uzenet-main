#!/usr/bin/env python3
"""Automated end-to-end CUzeboxEx verification for Dig Dug local 2P co-op."""
import json
import os
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'arcade/tools'))
from cuzebox_session import launch

ELF = ROOT / 'arcade/game-128k/DIGDUG-arcade-128k.elf'
ROM = ELF.with_suffix('.uze')
EMU = Path(os.environ.get('CUEX_EMULATOR', str(ROOT.parents[2] / 'cuzebox-ex/cuzebox')))
OUT = Path(tempfile.gettempdir())


def main():
    results = {}
    with launch(EMU, ROM, ELF) as s:
        s.mark_stack()
        s.boot_to_title(warmup=10)

        def sync(): s.run_to('ArcadeFrame')
        def gs(): return s.memory('arcade_game_state', 54)
        def p2(): return s.memory('arcade_p2_state', 14)
        def coop(): return s.memory('arcade_coop', 1)[0]
        def life(): return s.memory('arcade_life', 4)
        def cam(): return s.memory('arcade_camera_y', 1)[0]
        def enemies(): return s.memory('arcade_enemies', 88)
        def rocks(): return s.memory('arcade_rocks', 18)
        def health():
            ov = s.memory('arcade_overruns', 1)[0]
            un = s.memory('namco_underruns', 1)[0]
            assert ov == 0 and un == 0, f'Health fail: overruns={ov}, underruns={un}'

        def shot(name):
            p = OUT / f'{name}.png'
            s.command(f'SCREENSHOT {p}')
            return str(p)

        # 1. Title screen 3-option menu (LOCAL 1P / LOCAL 2P / UZENET) + wrap + UZENET guard
        sync()
        vbase = s.symbols['vram'] - 0x800000
        def cursors():
            return [s.read_sram(vbase + addr, 1)[0] for addr in (401, 457, 513)]
        assert coop() == 0x00, f'Expected default LOCAL 1P (0x00), got 0x{coop():02x}'
        assert cursors() == [246, 128, 128], f'Expected cursor on LOCAL 1P, got {cursors()}'
        shot('title_menu_1p')
        # Press DOWN -> LOCAL 2P (0x40)
        s.command('SET_INPUT 0 32 4')
        s.frames(6); sync()
        assert coop() == 0x40, f'Expected LOCAL 2P (0x40) after DOWN, got 0x{coop():02x}'
        assert cursors() == [128, 246, 128], f'Expected cursor on LOCAL 2P, got {cursors()}'
        shot('title_menu_2p')
        # Press DOWN -> UZENET (0x80)
        s.command('SET_INPUT 0 32 4')
        s.frames(6); sync()
        assert coop() == 0x80, f'Expected UZENET (0x80) after 2nd DOWN, got 0x{coop():02x}'
        assert cursors() == [128, 128, 246], f'Expected cursor on UZENET, got {cursors()}'
        shot('title_menu_uzenet')
        # Press START on UZENET -> begins UzeNet connect cleanly on Title, then B cancels!
        s.command('SET_INPUT 0 8 4')
        s.frames(12); sync()
        assert (s.memory('arcade_intro', 1)[0] & 128) != 0 and s.memory('arcade_requested_round', 1)[0] == 0, 'START on UZENET should stay on Title'
        assert s.memory('net_phase', 1)[0] > 0, 'START on UZENET should begin UzeNet session'
        s.command('SET_INPUT 0 1 4')  # BTN_B cancels UzeNet connect
        s.frames(10); sync()
        assert s.memory('net_phase', 1)[0] == 0, 'BTN_B should cancel UzeNet connect'
        # Press DOWN -> wraps back to LOCAL 1P (0x00), then UP -> wraps back to UZENET (0x80), then UP -> LOCAL 2P (0x40)
        s.command('SET_INPUT 0 32 4')
        s.frames(6); sync()
        assert coop() == 0x00 and cursors() == [246, 128, 128], f'Wrap DOWN failed: coop=0x{coop():02x} cur={cursors()}'
        s.command('SET_INPUT 0 16 4')
        s.frames(6); sync()
        assert coop() == 0x80 and cursors() == [128, 128, 246], f'Wrap UP failed: coop=0x{coop():02x} cur={cursors()}'
        s.command('SET_INPUT 0 16 4')
        s.frames(6); sync()
        assert coop() == 0x40 and cursors() == [128, 246, 128], f'UP to LOCAL 2P failed: coop=0x{coop():02x} cur={cursors()}'
        results['title_menu'] = 'PASS'

        # Press START on P1 to start Round 1 in 2P mode
        s.command('SET_INPUT 0 8 4')
        s.frames(20); sync()
        assert coop() == 0x41, f'Expected coop=0x41 in Round 1, got 0x{coop():02x}'
        # Wait for Round 1 entry + READY to complete (max 500 frames)
        for _ in range(70):
            if life()[0] == 0 and s.memory('arcade_intro', 1)[0] == 0:
                break
            s.frames(8); sync()
        assert life()[0] == 0, f'Game did not enter LIFE_ACTIVE: life={life()}'
        assert coop() == 0x41, f'Expected coop=0x41 at ArcadeFrame, got 0x{coop():02x}'
        assert (gs()[0], gs()[1]) == (97, 128), f'P1 spawn mismatch: {gs()[:2]}'
        assert (p2()[0], p2()[1]) == (129, 128), f'P2 spawn mismatch: {p2()[:2]}'
        # Check HUD shows '2' at col 1
        hud_p1 = int.from_bytes(bytes(s.read_sram(s.symbols['arcade_hud_pointers'] - 0x800000 + 2, 2)), 'little')
        expected_2 = s.symbols['arcade_game_tiles'] + 82 * 32
        # Wait 1 frame if blinked off
        if hud_p1 != expected_2:
            s.frames(34); sync()
            hud_p1 = int.from_bytes(bytes(s.read_sram(s.symbols['arcade_hud_pointers'] - 0x800000 + 2, 2)), 'little')
        assert hud_p1 == expected_2, f'HUD 2P glyph mismatch: 0x{hud_p1:04x} vs 0x{expected_2:04x}'
        shot('coop_spawn')
        results['spawn_and_hud'] = 'PASS'

        # 2. Both players move & dig independently in opposite directions
        s.command('SET_INPUT 0 64 50')   # P1 LEFT
        s.command('SET_INPUT 1 128 50')  # P2 RIGHT
        s.frames(50); sync()
        p1x, p1y = gs()[0], gs()[1]
        p2x, p2y = p2()[0], p2()[1]
        assert p1x < 85 and p2x > 140, f'Expected opposite digging, got P1=({p1x},{p1y}) P2=({p2x},{p2y})'
        score_after_dig = gs()[9] | (gs()[10] << 8)
        assert score_after_dig > 0, f'Expected dirt score > 0, got {score_after_dig}'
        shot('coop_dig')
        health()
        results['independent_dig'] = dict(p1=(p1x, p1y), p2=(p2x, p2y), score=score_after_dig)

        # 3. Vertical screen leash + midpoint camera while both alive
        # First freeze enemies safely (inactive) for deterministic leash/camera test
        en_saved = enemies()
        en_off = list(en_saved)
        for i in range(8):
            en_off[i * 11 + 2] |= 128
            en_off[i * 11 + 8] = 0x32
        # Leave slot 0 alive far away in corner so round doesn't clear!
        en_off[2] &= 0x7f; en_off[3] = 225; en_off[4] = 8; en_off[8] = 0x20
        s.write('arcade_enemies', en_off)

        # Place P1 at (97, 128) and P2 at (129, 128), push P1 UP and P2 DOWN
        a = gs(); a[0] = 97; a[1] = 128; a[2] = 0; a[3] = 0; s.write('arcade_game_state', a)
        b = p2(); b[0] = 129; b[1] = 128; b[2] = 4; b[3] = 4; s.write('arcade_p2_state', b)
        s.command('SET_INPUT 0 16 200')  # P1 UP
        s.command('SET_INPUT 1 32 200')  # P2 DOWN
        for _ in range(25):
            s.frames(8); sync()
            c = cam(); y1 = gs()[1]; y2 = p2()[1]
            top_lim = max(8, c - 16)
            bot_lim = min(240, c + 168)
            assert y1 >= top_lim - 2 and y2 <= bot_lim + 2, f'Leash violated! cam={c} y1={y1} y2={y2}'
        c_end, y1_end, y2_end = cam(), gs()[1], p2()[1]
        assert y1_end < 40 and y2_end > 160 and (y2_end - y1_end) <= 186, f'Unexpected leash span: cam={c_end} y1={y1_end} y2={y2_end}'
        shot('coop_leash')
        health()
        results['camera_leash'] = dict(cam=c_end, y1=y1_end, y2=y2_end)

        # 4. Double pumping same Pooka + clean pop & tether release
        # Place P1 at (97,128) facing right (2), P2 at (129,128) facing left (6), Pooka slot 1 at (113,128)
        a = gs(); a[0] = 97; a[1] = 128; a[2] = 2; a[3] = 2; a[5] = 16; a[18] &= 15; a[23] &= 1; a[24] &= 0xfc; a[53] &= 0xf7
        s.write('arcade_game_state', a)
        b = p2(); b[0] = 129; b[1] = 128; b[2] = 6; b[3] = 6; b[5] = 16; b[12] = 0; b[13] = 0
        s.write('arcade_p2_state', b)
        en_dp = list(en_off)
        en_dp[11 + 0] = 0       # Pooka active
        en_dp[11 + 1] = 0
        en_dp[11 + 2] = 0       # active
        en_dp[11 + 3] = 113     # x
        en_dp[11 + 4] = 128     # y
        en_dp[11 + 5] = 0
        en_dp[11 + 8] = 0x20    # sprite
        en_dp[11 + 9] = 6
        s.write('arcade_enemies', en_dp)
        score_before_dp = gs()[9] | (gs()[10] << 8)
        # Fire both harpoons simultaneously!
        s.command('SET_INPUT 0 1 8')
        s.command('SET_INPUT 1 1 8')
        s.frames(6); sync()
        h1 = gs()[18] >> 4
        h2 = p2()[13] >> 4
        shot('coop_double_pump')
        assert h1 == 2 and h2 == 2, f'Expected both hooked to slot 2 (1-based), got h1={h1} h2={h2}'
        # Continue holding/tapping pump on both to pop rapidly
        s.command('SET_INPUT 0 1 40')
        s.command('SET_INPUT 1 1 40')
        s.frames(40)
        s.frames(30); sync()  # allow pop explosion to finish
        en_after_dp = enemies()
        assert en_after_dp[11 + 2] & 128, f'Pooka did not pop! state={en_after_dp[11:22]}'
        assert (gs()[23] & 2) == 0 and (p2()[12] & 2) == 0, f'Tether leaked! gs23={gs()[23]} p2_12={p2()[12]}'
        assert (gs()[53] & 8) == 0 and (p2()[13] & 8) == 0, f'Cable leaked! gs53={gs()[53]} p2_13={p2()[13]}'
        score_after_dp = gs()[9] | (gs()[10] << 8)
        assert score_after_dp > score_before_dp, f'Score did not increase on pop'
        health()
        results['double_pump'] = dict(h1=h1, h2=h2, score_gain=(score_after_dp - score_before_dp) * 10)

        # 5. Rock crushes teammate P2 while P1 survives (0 lives lost!)
        lives_before = life()[2]
        rr_addr = s.symbols['arcade_round_rocks']
        r1_raw = s.read('FLASH', rr_addr + 1, 1)[0]
        r1_x = ((r1_raw & 0x0f) << 4) + 1
        r1_y = r1_raw & 0xf0
        # Carve an empty tunnel directly beneath rock 1 so it wobbles & falls naturally onto P2!
        r1_col = (r1_x - 17) // 8
        r1_row = (r1_y // 8) + 2  # world row of rock top; rock occupies r1_row..r1_row+1
        vram_base = s.symbols['vram'] - 0x800000
        for row in range(r1_row + 2, r1_row + 8):
            s.write_sram(vram_base + row * 28 + r1_col, [140, 140])
        # Place P2 directly under rock 1 at (r1_x, r1_y + 16), P1 safely away at (97, 128)
        b = p2(); b[0] = r1_x; b[1] = r1_y + 16; b[2] = 2; b[3] = 2; b[12] = 0; b[13] = 0
        s.write('arcade_p2_state', b)
        a = gs(); a[0] = 97; a[1] = 128; s.write('arcade_game_state', a)
        # Step until rock wobbles, falls, crushes P2, drags P2 down, shatters, and marks P2 down!
        crushed_seen = False
        for _ in range(90):
            s.frames(4); sync()
            if p2()[13] & 1:
                if not crushed_seen:
                    shot('coop_rock_crush')
                crushed_seen = True
            if coop() & 4:
                break
        assert crushed_seen, f'Rock did not crush P2! r1=({r1_x},{r1_y}) rk={rocks()[:3]} p2={p2()[:2]} p2_13={p2()[13]}'
        assert (coop() & 4) != 0 and (coop() & 2) == 0, f'Expected P2 down and P1 alive, coop=0x{coop():02x}'
        assert life()[2] == lives_before, f'Life lost when only P2 died! {life()[2]} vs {lives_before}'
        # Verify P1 can still move freely!
        p1x_before = gs()[0]
        s.command('SET_INPUT 0 64 20')
        s.frames(20); sync()
        assert gs()[0] < p1x_before, f'Survivor P1 frozen after P2 rock crush!'
        health()
        results['rock_kills_teammate'] = dict(r1_x=r1_x, r1_y=r1_y, lives_unchanged=life()[2], coop_hex=hex(coop()))

        # 6. Survivor P1 clears Round 1 -> BOTH revive alive in Round 2 (0 lives lost!)
        en_clear = list(en_off)
        en_clear[2] |= 128; en_clear[8] = 0x32  # kill last remaining enemy
        s.write('arcade_enemies', en_clear)
        for _ in range(90):
            s.frames(8); sync()
            if (gs()[7] == 2 and life()[0] == 0
                and s.memory('arcade_load_state', 1)[0] == 0
                and (s.memory('arcade_progress', 1)[0] & 0x60) == 0):
                break
        assert gs()[7] == 2, f'Did not advance to Round 2: round={gs()[7]} life={life()}'
        assert life()[2] == lives_before, f'Life lost on round clear revive! {life()[2]} vs {lives_before}'
        assert coop() == 0x41, f'Expected both alive (0x41) in Round 2, got 0x{coop():02x}'
        assert (gs()[0], gs()[1]) == (97, 128) and (p2()[0], p2()[1]) == (129, 128), f'Round 2 spawn wrong'
        shot('coop_round2_revive')
        health()
        results['round_clear_revive'] = dict(round=gs()[7], lives=life()[2], coop_hex=hex(coop()))

        # 7. P1 dies first -> P2 solos freely -> P2 dies -> TEAM WIPE decrements 1 life & respawns BOTH!
        lives_r2 = life()[2]
        en_hit = enemies()
        en_hit[0] = 0; en_hit[2] &= 0x7f; en_hit[3] = gs()[0]; en_hit[4] = gs()[1]; en_hit[8] = 0x20
        s.write('arcade_enemies', en_hit)
        s.frames(4); sync()
        assert (coop() & 2) != 0 and (coop() & 4) == 0, f'Expected P1 down and P2 alive, coop=0x{coop():02x}'
        assert life()[2] == lives_r2, f'Life lost when only P1 died!'
        p2y_before = p2()[1]
        s.command('SET_INPUT 1 32 30')
        s.frames(30); sync()
        assert p2()[1] > p2y_before, f'Solo P2 could not move after P1 died!'
        en_hit2 = enemies()
        en_hit2[0] = 0; en_hit2[2] &= 0x7f; en_hit2[3] = p2()[0]; en_hit2[4] = p2()[1]; en_hit2[8] = 0x20
        s.write('arcade_enemies', en_hit2)
        s.frames(6); sync()
        assert (gs()[5] & 0x80) != 0, f'Team wipe did not set G_FLAGS&0x80!'
        assert (coop() & 0x10) != 0, f'Expected COOP_WIPE_P2 set when P2 died last, coop=0x{coop():02x}'
        shot('coop_team_wipe_p2')
        for _ in range(80):
            s.frames(8); sync()
            if life()[0] == 0 and (gs()[5] & 0x80) == 0:
                break
        assert life()[0] == 0 and (gs()[5] & 0x80) == 0, f'Did not respawn after team wipe: life={life()}'
        assert life()[2] == lives_r2 - 1, f'Expected exactly 1 shared life lost: {life()[2]} vs {lives_r2 - 1}'
        assert coop() == 0x41, f'Expected both players alive after respawn, got 0x{coop():02x}'
        health()
        results['team_wipe_respawn'] = dict(lives_after=life()[2], coop_hex=hex(coop()))

        # 8. HSYNC Scanline Profile + 2P VBlank sync_pulse headroom during heavy simultaneous 2P gameplay!
        s.command('SCANLINE_PROFILE CLEAR')
        s.command('SCANLINE_PROFILE ENABLE')
        s.command('SET_INPUT 0 129 60')   # P1 RIGHT + PUMP
        s.command('SET_INPUT 1 65 60')    # P2 LEFT + PUMP
        s.frames(60)
        s.command('SET_INPUT 0 33 60')    # P1 DOWN + PUMP
        s.command('SET_INPUT 1 17 60')    # P2 UP + PUMP
        s.frames(60)
        s.command('SET_INPUT 0 65 60')    # P1 LEFT + PUMP
        s.command('SET_INPUT 1 129 60')   # P2 RIGHT + PUMP
        s.frames(60)
        prof = s.command('SCANLINE_PROFILE STATUS')
        rows = s.command('SCANLINE_PROFILE ROWS 0 300')
        s.command('SCANLINE_PROFILE DISABLE')
        health()
        bad_rows = [r for r in rows.get('rows', []) if r.get('min_cycles', 1820) != 1820 or r.get('max_cycles', 1820) != 1820]
        assert not bad_rows, f'Bad HSYNC scanlines detected: {bad_rows[:5]}'
        # Measure 2P ProcessSprites end sync_pulse headroom (Build 1 was 224 = 1 scanline margin; Build 2 >= 232!)
        pulses_2p = []
        for _ in range(12):
            s.run_to('ProcessSprites')
            s.step_out()
            ph = s.memory('sync_phase', 1)[0]
            pu = s.memory('sync_pulse', 1)[0]
            pulses_2p.append(262 if ph == 0 else pu)
        min_pulse_2p = min(pulses_2p)
        assert min_pulse_2p >= 232, f'Expected 2P VBlank sync_pulse >= 232 (10+ scanlines headroom), got {min_pulse_2p} ({pulses_2p})'
        results['vblank_2p_sync_pulse'] = dict(min=min_pulse_2p, margin_scanlines=min_pulse_2p - 223)

        # 9. Verify ALL debug cheats removed + Local in-game BACK/QUIT pause menu!
        sync()
        rnd_before = gs()[7]
        # Press X(0x200), Y(0x002), L(0x400), R(0x800) -> MUST NOT skip level!
        for btn in (0x200, 0x002, 0x400, 0x800):
            s.command(f'SET_INPUT 0 {btn} 4')
            s.frames(6); sync()
            assert gs()[7] == rnd_before and s.memory('arcade_requested_round', 1)[0] == 0, f'Debug cheat btn {btn:#x} still active!'
        # Press START -> opens BACK/QUIT menu & pauses Local 2P!
        s.command('SET_INPUT 0 8 2')
        s.frames(4); sync()
        assert s.memory('arcade_menu', 1)[0] == 1, f'START did not open menu: {s.memory("arcade_menu", 1)}'
        assert gs()[19] == 1, 'Local 2P did not pause when menu opened'
        # Verify centered VRAM box shows " ▶ BACK " / "   QUIT " after ProcessSprites!
        s.run_to('ProcessSprites'); s.step_out()
        shot('coop_menu_back')
        c_row = (cam() >> 3) + 10
        v_top = s.read_sram(vbase + c_row * 28 + 10, 8)
        v_bot = s.read_sram(vbase + (c_row + 1) * 28 + 10, 8)
        assert v_top == [255, 254, 255, 225, 224, 226, 234, 255], f'Menu row 0 mismatch: {v_top}'
        assert v_bot == [255, 255, 255, 240, 244, 232, 243, 255], f'Menu row 1 mismatch: {v_bot}'
        # DOWN moves arrow to QUIT, B closes menu and resumes!
        s.command('SET_INPUT 0 32 2')
        s.frames(4); sync()
        assert s.memory('arcade_menu', 1)[0] == 3
        s.command('SET_INPUT 0 1 2')
        s.frames(4); sync()
        assert s.memory('arcade_menu', 1)[0] == 0 and gs()[19] == 0, 'B did not close menu & unpause'
        # SELECT opens menu, DOWN -> QUIT, START -> returns cleanly to Title!
        s.command('SET_INPUT 0 4 2')
        s.frames(4); sync()
        assert s.memory('arcade_menu', 1)[0] == 1
        s.command('SET_INPUT 0 32 2')
        s.frames(4); sync()
        s.command('SET_INPUT 0 8 2')
        s.frames(16); sync()
        assert (s.memory('arcade_intro', 1)[0] & 128) != 0, 'QUIT from in-game menu did not return to Title!'
        assert s.memory('arcade_menu', 1)[0] == 0
        results['menu_and_no_cheats'] = 'PASS'

        results['scanline_profile'] = dict(status=prof, total_rows=len(rows.get('rows', [])), bad_rows=len(bad_rows))
        results['stack'] = s.stack_usage()
        print('PASS:', json.dumps(results, indent=2))


if __name__ == '__main__':
    main()
