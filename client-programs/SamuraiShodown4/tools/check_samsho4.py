"""Smoke-test the packed ROM and both controller ports on native CUzeBox.

Set SAMSHO4_TEST_SYNC=1 for a cycle-exact offline SYNC pin trace.
"""
import hashlib
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import tempfile
import time

from emulator_api import Api
from samsho4_sync import SyncTrace

ROOT = Path(__file__).resolve().parents[1]
OUT = Path(os.environ.get("SAMSHO4_TEST_OUT", ROOT / "build/samsho4"))
ROM = Path(os.environ.get("SAMSHO4_ROM", ROOT / "default/SAMSHO4.UZE"))


def main(report_name=None):
    sync_test = os.environ.get("SAMSHO4_TEST_SYNC") == "1"
    emulator = os.environ.get("CUZEBOX", ROOT.parents[1] / "tools/CUzeboxEX/cuzebox")
    symbols = {}
    for line in (OUT / "SFA2-walk.sym").read_text().splitlines():
        parts = line.split()
        if len(parts) in (3, 4):
            symbols[parts[-1]] = int(parts[0], 16)
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        port = probe.getsockname()[1]

    with tempfile.TemporaryDirectory(prefix="samsho4-test-") as temp:
        directory = Path(temp)
        target = directory / "SAMSHO4.UZE"
        shutil.copyfile(ROM, target)
        rom_sha256 = hashlib.sha256(target.read_bytes()).hexdigest()
        legacy=os.environ.get('SAMSHO4_LEGACY_EMULATOR')=='1'
        if legacy:
            (directory/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
        command=[str(emulator),str(target)] if legacy else [
            str(emulator), "--headless", "--paused", "--unthrottled",
            "--api-port", str(port), str(target),
        ]
        with subprocess.Popen(command,cwd=directory,
            env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},
            stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT) as process:
            api = None
            try:
                for _ in range(100):
                    try:
                        api = Api(port, skip_frontend=False)
                        break
                    except OSError:
                        if process.poll() is not None:
                            raise RuntimeError("CUzeBox exited before opening its API")
                        time.sleep(0.05)
                if api is None:
                    raise RuntimeError("CUzeBox API did not start")
                if legacy:api.command(f'LOAD_ROM WAIT {target}')
                report = check_sync(api, symbols) if sync_test else exercise(api, symbols)
            finally:
                if api is not None:
                    api.close()
                if process.poll() is None:
                    process.terminate()
                    process.wait(timeout=10)
    report["rom_sha256"] = rom_sha256
    filename = report_name or ("sync-checks.json" if sync_test else "smoke-checks.json")
    (OUT / filename).write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report, indent=2))


def check_sync(api, symbols):
    # Start at the game's first Timer1 ISR, after the bootloader hands off.
    api.command(f"RUN_TO {symbols['__vector_13'] // 2}")
    api.wait(180)
    assert api.command("READ_REGS")["pc"] == symbols["__vector_13"] // 2
    trace = SyncTrace(api, first_field=True)

    def read(name):
        return api.memory("SRAM", symbols[name], 1)[0]

    def wait_scene(menu):
        for _ in range(200):
            trace.frames(10)
            assert read("walk_error") in (0, 254, 255)
            if read("walk_error") == 0 and read("game_menu") == menu and read("walk_ready"):
                return
        raise AssertionError(f"Scene {menu} did not become ready")

    def tap(button, frames=8):
        api.command(f"SET_INPUT 0 {button} 3")
        trace.frames(frames)

    wait_scene(2)
    tap(8)  # Single
    wait_scene(1)
    tap(256)  # Confirm the fighter.
    wait_scene(3)
    tap(256)  # Continue from the dialogue.
    wait_scene(0)
    trace.frames(240)
    for opponent in (10, 7, 3, 5, 2, 11, 12, 1):
        for _ in range(30):
            if int.from_bytes(api.memory("SRAM", symbols["game_prefight"], 2), "little") < 48:
                break
            trace.frames(10)
        api.command(f"WRITE_MEM SRAM {(symbols['game'] & 4095) + 27} 1")
        wait_scene(3)
        assert read("game_opponent") == opponent
        tap(256)
        wait_scene(0)
    tap(4)  # Return to selection and load its assets again.
    wait_scene(1)
    return dict(passed=True, scope="game startup through title, select, arcade dialogue, combat and reload",
                **trace.report(minimum_fields=240))


def exercise(api, symbols):
    def read(name, size=1):
        return api.memory("SRAM", symbols[name], size)

    def word(name, player):
        return int.from_bytes(read(name, 4)[2 * player:2 * player + 2], "little")

    def write_word(name, player, value):
        address = (symbols[name] & 4095) + 2 * player
        api.command(f"WRITE_MEM SRAM {address} {value & 255} {value >> 8}")

    def pad(player, mask, fields):
        api.command(f"SET_INPUT {player} {mask} {fields}")

    def fighter(player):
        # AVR Fighter is int16 x followed by eight uint8 fields.
        start = 10 * player
        state = read("game", 20)[start:start + 10]
        return int.from_bytes(state[:2], "little", signed=True), state[2], state[5], state[6]

    def seed(player, x, hp=252):
        address = (symbols["game"] & 4095) + 10 * player
        api.command(f"WRITE_MEM SRAM {address} {x} 0")
        api.command(f"WRITE_MEM SRAM {address + 5} {hp}")

    def reset(player):
        pad(0, 0, 1)
        pad(1, 0, 1)
        api.frames(2)
        pad(player, 8, 3)
        api.frames(5)
        assert fighter(0) == (104, 0, 252, 0)
        assert fighter(1) == (184, 0, 252, 0)

    def wait_scene(menu, step=40):
        for _ in range(5000 // step):
            api.frames(step)
            error = read("walk_error")[0]
            assert error in (0, 254, 255), error
            if error == 0 and read("game_menu")[0] == menu and read("walk_ready") == b"\1":
                if menu == 0 and int.from_bytes(read("game_prefight", 2), "little") >= 48:
                    continue
                return
        raise AssertionError(f"Scene {menu} did not become ready")

    def tap(player, mask):
        # A fresh press needs a sampled release even when a faster load ends
        # before the previous confirm has been consumed by the game loop.
        pad(player, 0, 3)
        api.frames(4)
        pad(player, mask, 3)
        api.frames(8)

    tracks = json.loads((OUT / "assets.json").read_text())["audio_tracks"]

    def check_music(index):
        first, end, _ = tracks[index]
        assert read("loaded_music") == bytes((index,))
        assert read("spiram_adpcm_music_active") == b"\1"
        assert first <= read("producer_segment")[0] < end
        old = read("audio_music_tail")
        api.frames(3)
        assert read("audio_music_tail") != old

    wait_scene(2)
    check_music(len(tracks) - 1)
    api.screenshot(OUT / "title.png")
    assert read("walk_actors", 16)[4] == 20
    assert read("game_title_choice") == b"\0"
    tap(0, 8)
    wait_scene(1)
    assert read("game_mode") == b"\0"
    check_music(len(tracks) - 2)
    assert read("walk_actors", 16)[12] == 0
    tap(1, 256)
    assert read("game_select_slot") == b"\0"
    tap(0, 256)
    wait_scene(3)
    assert read("walk_actors", 16)[4] > 0 and read("walk_actors", 16)[12] > 0
    assert read("super_bg") == b"\5"
    api.screenshot(OUT / "dialogue.png")
    tap(0, 256)
    observed = set()
    calls = json.loads((OUT / "sound-reference.json").read_text())["common"]
    for _ in range(600):
        api.frames(4)
        if read("walk_ready") != b"\1" or read("walk_error") != b"\0":
            continue
        cue = read("banner")[0]
        if cue in (1, 2, 5) and read("audio_sfx_current")[0] == calls[{1: "FAIR", 2: "BATTLE1", 5: "ENGARDE"}[cue]]:
            if cue not in observed:
                api.screenshot(OUT / f"arcade-round-{cue}.png")
            observed.add(cue)
        if observed == {1, 2, 5}:
            break
    assert observed == {1, 2, 5}, observed
    wait_scene(0)
    check_music(read("game_opponent")[0])
    cpu_states = set()
    cpu_positions = set()
    for _ in range(90):
        api.frames(4)
        cpu = fighter(1)
        cpu_states.add(cpu[1])
        cpu_positions.add(cpu[0])
    assert len(cpu_positions) > 4 and 0 in cpu_states and 4 in cpu_states, cpu_states
    assert cpu_states & {2, 3, 11, 12} and fighter(0)[2] < 252, (cpu_states, fighter(0))
    # Simulate a settled match result to exercise campaign progression.
    for battle, opponent in enumerate((10, 7, 3, 5, 2, 11, 12, 1), 1):
        api.command(f"WRITE_MEM SRAM {(symbols['game'] & 4095) + 27} 1")
        wait_scene(3)
        assert read("ss4_single_battle") == bytes((battle,))
        assert read("game_opponent") == bytes((opponent,))
        tap(0, 256)
        wait_scene(0)
        assert read("game_opponent") == bytes((opponent,))
        assert fighter(0)[2] == fighter(1)[2] == 252
        if opponent in (11, 12):
            check_music(opponent)
            assert read("walk_actors", 16)[12] > 0
    api.command(f"WRITE_MEM SRAM {(symbols['game'] & 4095) + 27} 1")
    wait_scene(4)
    assert read("ss4_single_battle") == b"\0"
    api.screenshot(OUT / "ending.png")
    ending_loads = read("walk_load_count", 2)
    api.frames(200)
    assert read("game_menu") == b"\4" and read("ss4_single_battle") == b"\1"
    assert read("walk_load_count", 2) == ending_loads
    for page in range(2, 12):
        tap(0, 256)
        wait_scene(4)
        assert read("ss4_single_battle") == bytes((page,))
        assert read("walk_load_count", 2) == ending_loads
    tap(0, 256)
    wait_scene(1)
    tap(0, 1)
    wait_scene(2)
    tap(0, 64)
    assert read("game_title_choice") == b"\2"
    tap(0, 128)
    tap(1, 128)
    assert read("game_title_choice") == b"\1"
    tap(1, 8)
    wait_scene(1)
    assert read("game_select_slot") == b"\0"
    assert read("game_player") == b"\0" and read("game_opponent") == b"\6"
    tap(1, 1)  # Physical B returns to the title before either player is locked.
    wait_scene(2)
    tap(0, 8)
    wait_scene(1)
    api.screenshot(OUT / "character-select.png")
    front = int.from_bytes(read("walk_front", 2), "little") - 61
    preview_bounds = read("bounds", 1024)
    previews = read("walk_actors", 16)
    for player in (0, 1):
        offset = front * 512 + player * 256
        assert preview_bounds[offset:offset + 2] == bytes((0, 76)), (player, offset)
        actor = previews[player * 8:(player + 1) * 8]
        assert actor[4:] == bytes((76, 52, 2 + 80 * player, 19)), actor
    poses = [set(), set()]
    for _ in range(12):
        api.frames(3)
        actors = read("walk_actors", 16)
        for player in (0, 1):
            poses[player].add(actors[player * 8:player * 8 + 4])
    assert all(len(frames) >= 3 for frames in poses), poses

    tap(0, 32)
    assert read("game_player") == b"\4" and read("game_opponent") == b"\6"
    tap(0, 16)
    assert read("game_player") == b"\0"
    tap(0, 256)  # Physical A locks only this controller.
    assert read("game_select_slot") == b"\1"
    assert read("walk_effects", 12)[4] == 0x81
    tap(0, 128)
    assert read("game_player") == b"\0"
    tap(0, 1)
    assert read("game_select_slot") == b"\0"
    while read("game_opponent") != b"\0":
        tap(1, 64)
    assert read("game_opponent") == b"\0"
    tap(0, 8)
    assert read("game_menu") == b"\1"
    tap(1, 256)
    wait_scene(0)
    assert fighter(0) == (104, 0, 252, 0)
    assert fighter(1) == (184, 0, 252, 0)
    api.screenshot(OUT / "match.png")
    assert read("walk_shown", 6)[5] == 80
    for direction, camera in ((64, 0), (128, 160)):
        pad(0, direction, 350)
        pad(1, direction, 350)
        api.frames(350)
        assert read("walk_shown", 6)[5] == camera
    reset(0)

    buttons = (2, 512, 256, 1)
    for port, forward in ((0, 128), (1, 64)):
        dash_clips = set()
        for button in buttons:
            reset(port)
            pad(port, forward, 2)
            api.frames(2)
            api.frames(3)
            pad(port, forward, 6)
            api.frames(6)
            assert fighter(port)[1] == 23, (port, button, fighter(port))
            pad(port, forward | button, 3)
            api.frames(4)
            assert fighter(port)[1] == 27, (port, button, fighter(port))
            dash_clips.add(read("ss4", 106)[53 * port + 45])
        assert len(dash_clips) == len(buttons), (port, dash_clips)
    reset(0)

    pad(0, 128, 24)
    pad(1, 64, 24)
    api.frames(26)
    assert 104 < fighter(0)[0] < fighter(1)[0] < 184

    for controller in (0, 1):
        for mask, expected_state in zip(buttons, (2, 2, 2, 3)):
            reset(controller)
            pad(controller, mask, 3)
            api.frames(5)
            assert fighter(controller)[1] == expected_state, (controller, mask, fighter(controller))

    # The MVS accepts a rolling finish or a short gap before the slash.
    # Exercise both facings with the same physical controller inputs as play.
    special_inputs = 0
    for controller in (0, 1):
        forward, back = (128, 64) if controller == 0 else (64, 128)
        for direction in (forward, back):
            diagonal = 32 | direction
            for slash, finish, delay in ((2, diagonal, 0), (512, direction, 5), (256, 0, 11)):
                reset(controller)
                for mask, fields in ((direction, 2), (32, 2), (diagonal, 2), (finish, delay)):
                    if fields:
                        pad(controller, mask, fields)
                        api.frames(fields)
                pad(controller, finish | slash, 3)
                api.frames(4)
                assert fighter(controller)[1] == 9, (controller, direction, slash, fighter(controller))
                special_inputs += 1
        for sequence in (((forward, 2), (32, 2), (forward | 2, 3)),
                         ((forward, 2), (32, 2), (32 | forward, 2), (0, 16), (2, 3))):
            reset(controller)
            for mask, fields in sequence:
                pad(controller, mask, fields)
                api.frames(fields)
            assert fighter(controller)[1] in (2, 11), (controller, sequence, fighter(controller))

    tornado_reference = json.loads((OUT / "tornado-reference.json").read_text())
    tornado_damage = []
    for controller in (0, 1):
        forward = 128 if controller == 0 else 64
        for slash, strength in zip(buttons[:3], "ABC"):
            reset(controller)
            for mask in (32, 32 | forward, forward | slash):
                pad(controller, mask, 3)
                api.frames(3)
            assert fighter(controller)[1] == 8, (controller, strength, fighter(controller))
            api.frames(35)
            assert read("walk_effects", 12)[controller * 6 + 2] > 0, (controller, strength)
            api.frames(120)
            damage = 252 - fighter(controller ^ 1)[2]
            assert damage == tornado_reference[strength]["damage"], (controller, strength, damage)
            tornado_damage.append(damage)
    reset(0)
    for mask in (32, 32 | 128, 128 | 2):
        pad(1, 128 | 32, 4)
        pad(0, mask, 3)
        api.frames(3)
    pad(1, 128 | 32, 90)  # Crouch guard keeps the defender within range.
    api.frames(90)
    assert fighter(1)[2] == 251, fighter(1)

    sound = json.loads((OUT / "sound-reference.json").read_text())
    haohmaru = sound["fighters"]["haohmaru"]
    reset(0)
    pad(0, 16, 3)
    api.frames(8)
    assert read("audio_sfx_current", 2)[0] == sound["common"]["JUMP"]
    api.frames(75)
    assert read("audio_sfx_current", 2)[0] == sound["common"]["LAND"]

    reference = json.loads((OUT / "combat-reference.json").read_text())
    damage = {}
    for posture, first in (("near", 0), ("far", 4), ("low", 8)):
        damage[posture] = []
        for kind, mask in enumerate(buttons):
            reset(0)
            seed(0, 48)
            seed(1, 102 if posture == "far" else 72)
            if posture == "low":
                mask |= 32
            pad(0, mask, 4)
            if posture == "far":
                api.frames(3)
                seed(1, 72)
            api.frames(28)
            dealt = 252 - fighter(1)[2]
            assert dealt == reference[first + kind]["damage"], (posture, kind, dealt, fighter(1))
            damage[posture].append(dealt)
            effect = haohmaru["hit"][first + kind][0]
            assert read("audio_sfx_current", 2)[1] == effect, (posture, kind, effect)
            if posture == "near" and kind == 3:
                api.screenshot(OUT / "kick.png")

    damage["air"] = []
    for kind, mask in enumerate(buttons):
        reset(0)
        seed(0, 48)
        seed(1, 64)
        pad(0, 16, 3)
        api.frames(2)
        pad(1, 16, 3)
        api.frames(13)
        pad(0, mask, 3)
        api.frames(24)
        dealt = 252 - fighter(1)[2]
        assert dealt == reference[12 + kind]["damage"], (kind, dealt, fighter(1))
        damage["air"].append(dealt)

    modifiers = json.loads((OUT / "damage-modifiers.json").read_text())
    constants = modifiers["constants"]
    cap = constants["RAGE_CAP"]
    duration = constants["RAGE_DURATION"]
    modifier_damage = {"rage": [], "low_health": []}
    for case in modifiers["cases"]:
        mode, hp = case["mode"], case["hp"]
        if mode not in modifier_damage:
            continue
        reset(0)
        seed(0, 48)
        seed(1, 72, hp)
        if mode == "rage":
            write_word("ss4_rage", 0, cap)
            write_word("ss4_rage_left", 0, duration)
        pad(0, buttons["ABCD".index(case["button"])], 4)
        api.frames(28)
        dealt = hp - fighter(1)[2]
        assert dealt == case["damage"], (case, dealt, fighter(1))
        assert word("ss4_rage", 1) == dealt * constants["RAGE_GAIN"]
        modifier_damage[mode].append(dealt)

    reset(0)
    seed(0, 48)
    seed(1, 72)
    write_word("ss4_rage", 1, cap - 256)
    pad(0, buttons[0], 4)
    for _ in range(24):
        api.frames(1)
        if fighter(1)[2] < 252:
            break
    assert word("ss4_rage", 1) == cap
    assert word("ss4_rage_left", 1) == duration
    api.frames(3)
    assert word("ss4_rage_left", 1) == duration
    api.frames(duration + 75)
    assert word("ss4_rage", 1) == word("ss4_rage_left", 1) == 0

    counter_damage = {}
    for rage in (False, True):
        for delay in (4, 3, 5, 2, 1):
            reset(0)
            seed(0, 48)
            seed(1, 72)
            if rage:
                write_word("ss4_rage", 0, cap)
                write_word("ss4_rage_left", 0, duration)
            random_before = read("ss4_counter_index")
            pad(0, buttons[2], 4)
            api.frames(delay)
            pad(1, buttons[2], 4)
            for _ in range(20):
                api.frames(1)
                if fighter(1)[2] < 252 or fighter(0)[2] < 252:
                    break
            if fighter(0)[2] == 252 and fighter(1)[2] < 252 and read("ss4_counter_index") != random_before:
                break
        else:
            raise AssertionError(f"No clean heavy counter hit for rage={rage}")
        dealt = 252 - fighter(1)[2]
        clean = modifier_damage["rage"][2] if rage else damage["near"][2]
        counter_base = constants["COUNTER_BASE"]
        random_table = modifiers["counter_random"]
        counter_percent = counter_base + (random_table[read("ss4_counter_index")[0]] & 15)
        assert dealt == (clean * 256 // 100 * counter_percent) >> 8, (rage, dealt, counter_percent)
        counter_damage["rage" if rage else "normal"] = dealt

    reset(0)
    assert all(word("ss4_rage", i) == word("ss4_rage_left", i) == 0 for i in (0, 1))
    seed(0, 0)
    seed(1, 128)
    pad(0, 256, 3)
    def game_tick():
        return int.from_bytes(read("game", 22)[20:22], "little")
    start = end = None
    previous_tick = game_tick()
    for _ in range(100):
        api.frames(1)
        tick = game_tick()
        state = fighter(0)[1]
        if state == 2 and start is None:
            start = (previous_tick + 1, tick)
        if start is not None and state == 0:
            end = (previous_tick + 1, tick)
            break
        previous_tick = tick
    assert start and end, (start, end, fighter(0))
    # A snapshot can consume more than one queued field between observations.
    duration = reference[6]["whiff_fields"]
    assert end[0] - start[1] <= duration <= end[1] - start[0], (start, end, duration)
    assert fighter(1)[2] == 252
    assert read("audio_sfx_current", 2)[0] == haohmaru["swing"][6]

    reset(1)
    seed(0, 104)
    seed(1, 128)
    pad(1, 128, 35)
    pad(0, 256, 3)
    api.frames(25)
    assert fighter(1)[2] == 252 and fighter(1)[1] == 6, fighter(1)
    assert word("ss4_rage", 1) == 0
    assert read("audio_sfx_current", 2)[1] == haohmaru["guard"][2]

    reset(0)
    seed(0, 48)
    seed(1, 72, hp=1)
    pad(0, 256, 3)
    api.frames(30)
    assert fighter(1)[1:3] == (7, 0)
    assert read("audio_sfx_current", 2)[1] == sound["common"]["KO"]
    api.screenshot(OUT / "knockout.png")
    bounce_seen = False
    for _ in range(110):
        api.frames(4)
        bounce_seen |= read("audio_sfx_current", 2)[1] == sound["common"]["KO_BOUNCE"]
        if fighter(0)[1] == 26:
            break
    assert fighter(0)[1] == 26 and fighter(1)[1:4] == (7, 0, 0), (fighter(0), fighter(1))
    assert bounce_seen
    api.screenshot(OUT / "knockdown.png")
    api.screenshot(OUT / "victory.png")
    reset(1)
    assert read("walk_missed") == b"\0"
    assert read("audio_sfx_underruns", 2) == b"\0\0"
    genjuro = exercise_genjuro(api, read, pad, fighter, seed, reset, buttons, word, write_word, tap, wait_scene)
    added = exercise_new_fighters(api, read, pad, fighter, seed, reset, buttons,
                                  tap, wait_scene, word, write_word, check_music)
    boss_routes = exercise_playable_bosses(api, symbols, read, tap, wait_scene, fighter, seed, reset)
    assert read("audio_music_underruns") == b"\0"
    return {"passed": True, "title_and_character_select": True, "single_cpu": True,
            "victory_animation": True, "cpu_states": sorted(cpu_states),
            "haohmaru_special_inputs": special_inputs, "haohmaru_tornado_damage": tornado_damage, "genjuro": genjuro,
            "new_fighters": added, "boss_routes": boss_routes, "controller_ports": 2, "attack_damage": damage,
            "modified_damage": modifier_damage, "counter_damage": counter_damage, "rage_expiry": True,
            "out_of_range_whiff": True, "guard": True, "knockdown": True, "restart": True,
            "arcade_sound_dispatch": True, "arcade_music_dispatch": True, "music_underruns": 0,
            "missed_spi_deadlines": 0, "effect_audio_underruns": 0}


def exercise_playable_bosses(api, symbols, read, tap, wait_scene, fighter, seed, reset):
    def pick(port, target):
        name = ("game_player", "game_opponent")[port]
        while (current := read(name)[0]) != target:
            tap(port, 128 if current < target else 64)
            assert read(name)[0] != current
        tap(port, 256)

    tap(0, 4)
    wait_scene(1)
    pick(0, 11)
    pick(1, 12)
    wait_scene(0)
    assert read("game_player") == b"\x0b" and read("game_opponent") == b"\x0c"
    for port in range(2):
        reset(port)
        seed(0, 48)
        seed(1, 67)
        tap(port, 2)
        api.frames(30)
        assert fighter(port ^ 1)[2] < 252
    tap(0, 4)
    wait_scene(1)
    tap(0, 1)
    wait_scene(2)
    tap(0, 64)
    tap(0, 256)
    wait_scene(1)

    amakusa_route = (4, 9, 7, 6, 11, 12, 10)
    pick(0, 11)
    for opponent in amakusa_route:
        wait_scene(3)
        assert read("game_opponent")[0] == opponent
        tap(0, 256)
        # The computer may strike within 40 frames; read the health first.
        wait_scene(0, 4)
        assert fighter(0)[2] == 252
        api.command(f"WRITE_MEM SRAM {(symbols['game'] & 4095) + 27} 1")
    for page in range(16):
        wait_scene(4)
        assert read("ss4_single_battle")[0] == page
        tap(0, 256)
    wait_scene(1)

    zankuro_route = (6, 10, 7, 3, 5, 2, 11, 1)
    pick(0, 12)
    wait_scene(0, 4)
    for opponent in zankuro_route:
        assert read("game_opponent")[0] == opponent
        assert fighter(0)[2] == 252
        api.command(f"WRITE_MEM SRAM {(symbols['game'] & 4095) + 27} 1")
        # The next fight also has menu ID zero. Step across the transition.
        api.frames(8)
        wait_scene(1 if opponent == zankuro_route[-1] else 0, 4)
    return {"amakusa": amakusa_route, "zankuro": zankuro_route}


def exercise_genjuro(api, read, pad, fighter, seed, reset, buttons, word, write_word, tap, wait_scene):
    def choose(player, expected):
        tap(player, 4)
        wait_scene(1)
        tap(player, 128 if expected else 64)
        name = ("game_player", "game_opponent")[player]
        assert read(name)[0] == expected
        tap(player, 256)
        tap(player ^ 1, 256)
        wait_scene(0)
        assert fighter(0) == (104, 0, 252, 0) and fighter(1) == (184, 0, 252, 0)

    choose(1, 1)
    api.screenshot(OUT / "genjuro-match.png")
    seed(0, 48)
    seed(1, 72)
    pad(1, buttons[0], 4)
    api.frames(30)
    assert fighter(0)[2] == 244, fighter(0)

    choose(0, 1)
    reference = json.loads((OUT / "combat-reference-genjuro.json").read_text())
    damage = {}
    for posture, first in (("near", 0), ("far", 4), ("low", 8), ("air", 12)):
        damage[posture] = []
        for kind, mask in enumerate(buttons):
            reset(0)
            seed(0, 48)
            seed(1, 102 if posture == "far" else 64 if posture == "air" else 72)
            if posture == "air":
                pad(0, 16, 3)
                api.frames(2)
                pad(1, 16, 3)
                api.frames(13)
            if posture == "low":
                mask |= 32
            pad(0, mask, 4)
            if posture == "far":
                api.frames(3)
                seed(1, (70, 72, 94, 72)[kind])
            expected = reference[first + kind]
            fields = expected["whiff_fields"] + 75
            expected_hits = [contact["damage"] for contact in expected["contacts"]]
            if len(expected_hits) > 1:
                contacts = []
                health = 252
                for _ in range(fields // 2):
                    api.frames(2)
                    current = fighter(1)[2]
                    if current < health:
                        contacts.append(health - current)
                        health = current
                assert contacts == expected_hits, (posture, kind, contacts, expected_hits)
            else:
                api.frames(fields)
            dealt = 252 - fighter(1)[2]
            assert dealt == expected["damage"], (posture, kind, dealt, expected["damage"], fighter(1))
            damage[posture].append(dealt)

    modifiers = json.loads((OUT / "damage-modifiers-genjuro.json").read_text())
    constants = modifiers["constants"]
    modified_damage = {}
    for case in modifiers["cases"]:
        mode = case["mode"]
        if case["button"] != "C" or mode not in ("rage", "low_health"):
            continue
        reset(0)
        seed(0, 48)
        seed(1, 72, case["hp"])
        if mode == "rage":
            write_word("ss4_rage", 0, constants["RAGE_CAP"])
            write_word("ss4_rage_left", 0, constants["RAGE_DURATION"])
        pad(0, buttons[2], 4)
        api.frames(100)
        dealt = case["hp"] - fighter(1)[2]
        assert dealt == case["damage"], (mode, dealt, case["damage"])
        assert word("ss4_rage", 1) == dealt * constants["RAGE_GAIN"]
        modified_damage[mode] = dealt

    reset(0)
    seed(0, 104)
    seed(1, 128)
    pad(1, 128, 90)
    pad(0, buttons[3], 4)
    api.frames(80)
    assert fighter(1)[2] == 252 and word("ss4_rage", 1) == 0, fighter(1)

    reset(0)
    seed(0, 48)
    seed(1, 72, hp=1)
    pad(0, buttons[2], 4)
    api.frames(32)
    assert fighter(1)[1:3] == (7, 0), fighter(1)
    api.screenshot(OUT / "genjuro-knockdown.png")
    choose(0, 0)
    choose(1, 0)
    assert read("walk_missed") == b"\0"
    assert read("audio_sfx_underruns", 2) == b"\0\0"
    return {"both_ports": True, "attack_damage": damage, "modified_damage": modified_damage,
            "guard": True, "knockdown": True}


def exercise_new_fighters(api, read, pad, fighter, seed, reset, buttons, tap, wait_scene, word, write_word, check_music):
    def select_pair(first, second):
        tap(0, 4)
        wait_scene(1)
        for player, (name, target) in enumerate(zip(("game_player", "game_opponent"), (first, second))):
            while (current := read(name)[0]) != target:
                tap(player, 128 if current < target else 64)
                assert read(name)[0] != current, (player, current, target)
            tap(player, 256)
        wait_scene(0)

    result = {}
    for identity, name in ((2, "kazuki"), (3, "jubei"), (4, "sogetsu"), (5, "kyoshiro"), (6, "ukyo")):
        select_pair(identity, identity)
        check_music(identity)
        reference = json.loads((OUT / f"combat-reference-{name}.json").read_text())
        damage = {}
        for posture, first in (("near", 0), ("far", 4), ("low", 8), ("air", 12)):
            damage[posture] = []
            for kind, mask in enumerate(buttons):
                reset(0)
                seed(0, 48)
                seed(1, 102 if posture == "far" else 64 if posture == "air" else 72)
                if posture == "air":
                    pad(0, 16, 3)
                    defender_delay = 8 if name in ("ukyo", "sogetsu") and kind == 1 else 2
                    api.frames(defender_delay)
                    pad(1, 16, 3)
                    api.frames(15 - defender_delay)
                if posture == "low":
                    mask |= 32
                pad(0, mask, 4)
                if posture == "far":
                    api.frames(3)
                    seed(1, 74)
                expected = reference[first + kind]
                api.frames(expected["whiff_fields"] + 75)
                dealt = 252 - fighter(1)[2]
                assert dealt == expected["damage"], (name, posture, kind, dealt, expected["damage"])
                damage[posture].append(dealt)

        modifiers = json.loads((OUT / f"damage-modifiers-{name}.json").read_text())
        constants = modifiers["constants"]
        modified_damage = {}
        for case in modifiers["cases"]:
            mode = case["mode"]
            if case["button"] != "C" or mode not in ("rage", "low_health"):
                continue
            reset(0)
            seed(0, 48)
            seed(1, 72, case["hp"])
            if mode == "rage":
                write_word("ss4_rage", 0, constants["RAGE_CAP"])
                write_word("ss4_rage_left", 0, constants["RAGE_DURATION"])
            pad(0, buttons[2], 4)
            api.frames(100)
            dealt = case["hp"] - fighter(1)[2]
            assert dealt == case["damage"], (name, mode, dealt, case["damage"])
            assert word("ss4_rage", 1) == dealt * constants["RAGE_GAIN"]
            modified_damage[mode] = dealt

        reset(1)
        seed(0, 48, hp=1)
        seed(1, 72)
        pad(1, buttons[2], 4)
        api.frames(80)
        assert fighter(0)[1:3] == (7, 0), (name, fighter(0))
        result[name] = {"attack_damage": damage, "modified_damage": modified_damage,
                        "both_ports": True, "knockdown": True}

    select_pair(4, 5)
    api.screenshot(OUT / "sogetsu-vs-kyoshiro.png")
    seed(0, 48)
    seed(1, 72)
    pad(0, buttons[0], 4)
    api.frames(40)
    assert fighter(1)[2] < 252
    assert read("walk_missed") == b"\0"
    assert read("audio_sfx_underruns", 2) == b"\0\0"
    return result


if __name__ == "__main__":
    main()
