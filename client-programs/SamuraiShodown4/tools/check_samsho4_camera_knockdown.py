"""Exercise rising-slash knockdowns and vertical camera movement with real inputs."""
import json, re

import check_samsho4 as checks
from samsho4_sync import SyncTrace


def exercise(api, symbols):
    def read(name, size=1):
        return api.memory("SRAM", symbols[name], size)

    def write(name, values, offset=0):
        address = (symbols[name] & 4095) + offset
        api.command(f"WRITE_MEM SRAM {address} " + " ".join(map(str, values)))

    def tap(port, button):
        api.command(f"SET_INPUT {port} 0 4")
        api.frames(5)
        api.command(f"SET_INPUT {port} {button} 4")
        api.frames(10)

    def wait_scene(menu):
        for _ in range(500):
            api.frames(10)
            if (read("game_menu") == bytes([menu]) and read("walk_ready") == b"\1"
                    and read("walk_error") == b"\0"):
                return
        raise AssertionError(("Scene did not become ready", menu))

    wait_scene(2)
    tap(0, 128)  # VERSUS: keep the target stationary rather than running AI.
    tap(0, 8)
    wait_scene(1)
    results = []
    sync_results = None
    frontend = (checks.OUT / "samsho4_frontend.h").read_text()
    found = [re.search(r"#define " + name + r" (\w+)", frontend) for name in ("SS4_STAGE_HEADROOM", "SS4_HEADROOM_SLOT")]
    headroom = tuple(int(m[1], 0) for m in found) if all(found) else None
    bounce_sound = json.loads((checks.OUT / "sound-reference.json").read_text())["common"]["KO_BOUNCE"]

    def check_camera_buffers():
        # Freeze a high pose so both framebuffer banks finish at one offset.
        for player in (0, 1):
            write("game", [2], player * 10 + 2)
            write("ss4", [200], player * 53 + 48)
        write("game", [100], 6)
        api.frames(30)
        offset = read("camera_y")[0]
        assert offset > 0 and read("history_camera_y", 2) == bytes([offset, offset])
        actors = read("walk_actors", 16)
        scanrows = read("walk_scanrows", 387)
        background = int.from_bytes(read("scene_background", 4), "little")
        samples = 0
        for bank in (61, 62):
            for row in (16, 40, 80, 120):
                # Six HUD lines precede framebuffer rows 16 through 127.
                scan_index = (row - 16 + 6) * 3
                screen_address = int.from_bytes(scanrows[scan_index + 1:scan_index + 3], "big")
                for column in (0, 79):
                    if any(actors[i + 4] and actors[i + 6] <= column * 2 < actors[i + 6] + actors[i + 4]
                           and int.from_bytes(actors[i + 7:i + 8], "little", signed=True) <= row
                           < int.from_bytes(actors[i + 7:i + 8], "little", signed=True) + actors[i + 5]
                           for i in (0, 8)):
                        continue
                    actual = api.memory("SPIRAM", (bank << 16) + screen_address + column, 1)
                    # Above the resting view the stage's headroom rows show, or black without them.
                    expected = (api.memory("SPIRAM", headroom[1] + (row - offset + headroom[0]) * 200 + screen_address % 200 + column, 1)
                                if row < offset and headroom and row + headroom[0] >= offset else b"\x11" if row < offset else
                                api.memory("SPIRAM", background + (row-offset) * 200 + screen_address % 200 + column, 1))
                    assert actual == expected, ("Incorrect vertical background", bank, row, column, offset)
                    samples += 1
        assert samples >= 8
        # Returning to ground restores all 400 pixels, including hidden columns.
        write("game", [0], 6)
        api.frames(60)
        assert read("camera_y") == b"\0" and read("history_camera_y", 2) == b"\0\0"
        for bank in (61, 62):
            for row in (16, 40, 80, 120):
                for column in (0, 199):
                    actual = api.memory("SPIRAM", (bank << 16) + row * 200 + column, 1)
                    expected = api.memory("SPIRAM", background + row * 200 + column, 1)
                    assert actual == expected, ("Stale offscreen background", bank, row, column)
        return samples

    background_samples = 0
    for first, second in ((0, 0), (1, 0), (0, 1), (1, 1)):
        write("game_player", [first])
        write("game_opponent", [second])
        tap(0, 256)
        tap(1, 256)
        wait_scene(0)
        for button in (2, 512, 256):
            tap(0, 8)
            write("game_prefight", [0, 0])
            api.frames(8)
            write("game", [48, 0])
            write("game", [66, 0], 10)
            trace = SyncTrace(api)
            for buttons in (128, 32, 160 | button):
                api.command(f"SET_INPUT 0 {buttons} 4")
                trace.frames(4)
            states, heights, views, health = set(), [], [], []
            screenshot = heard_bounce = False
            for field in range(320):
                api.frames(1)
                if field % 10 == 9:
                    trace.drain()
                    front = int.from_bytes(read("walk_front", 2), "little") - 61
                    if read("history_camera_y", 2)[front]:
                        actors = read("walk_actors", 16)
                        for i in (0, 8):
                            if actors[i + 5]:
                                top = int.from_bytes(actors[i + 7:i + 8], "little", signed=True)
                                assert top >= 16, ("Fighter above viewport", first, second, button, top)
                game = read("game", 20)
                states.add(game[12])
                heights.append(game[16])
                views.append(read("camera_y")[0])
                health.append(game[15])
                underruns = read("audio_sfx_underruns", 2)
                if underruns != b"\0\0":
                    raise AssertionError(("SFX underrun", first, second, button, field, underruns.hex(),
                                          read("camera_y")[0], game.hex()))
                heard_bounce |= read("audio_sfx_current", 2)[1] == bounce_sound
                if views[-1] >= 60 and not screenshot:
                    api.screenshot(checks.OUT / f"camera-rising-slash-{first}-{second}-{button}.png")
                    screenshot = True
            assert min(health) < 252, ("Rising slash did not hit", first, second, button)
            assert {14, 15, 16} <= states, ("Incomplete knockdown", first, second, button, states)
            assert game[12] == 0 and game[16] == 0, ("Did not recover", game)
            assert heard_bounce, ("Missing arcade body-impact sound", first, second, button)
            assert max(views) > 0 and views[-1] == 0, ("Camera did not follow and settle", views)
            assert read("history_camera_y", 2) == b"\0\0"
            assert read("walk_error") == b"\0"
            sync_results = trace.report(minimum_fields=330)
            api.command("LOGIC_TRACE DISABLE")
            result = dict(attacker=first, defender=second, button=button,
                          damage=252-min(health), max_height=max(heights),
                          camera_offset=max(views), states=sorted(states))
            results.append(result)
            print("Verified rising slash", result, flush=True)
        if (first, second) == (1, 0):
            background_samples = check_camera_buffers()
        tap(0, 4)
        wait_scene(1)
        assert read("camera_y") == b"\0"
    assert read("audio_sfx_underruns", 2) == b"\0\0", read("audio_sfx_underruns", 2).hex()
    assert read("audio_music_underruns") == b"\0"
    return dict(passed=True, cases=results, sync=sync_results, background_samples=background_samples)


if __name__ == "__main__":
    checks.exercise = exercise
    checks.main("camera-knockdown-checks.json")
