"""Compare every executed rising-slash reaction record with the MVS capture."""
import json
import os

import check_samsho4 as checks
from build_samsho4 import ROSTER


def exercise(api, symbols):
    attacker_port = int(os.environ.get("SAMSHO4_RISING_ATTACKER_PORT", "0"))
    victim_port = attacker_port ^ 1
    fighter_offset, playback_offset = victim_port * 10, victim_port * 53
    references = json.loads((checks.OUT / "rising-reaction-reference.json").read_text())
    defenders = [int(n) for n in os.environ.get("SAMSHO4_RISING_DEFENDERS", "0,1,2,3,4,5,6,7,8,9,10,11,12").split(",")]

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
        for _ in range(200):
            api.frames(10)
            if (read("game_menu") == bytes([menu]) and read("walk_ready") == b"\1"
                    and read("walk_error") == b"\0"):
                return
        raise AssertionError(("Scene did not become ready", menu))

    def record(playback):
        return (playback[45], playback[0], int.from_bytes(playback[1:3], "little"),
                playback[3], int.from_bytes(playback[4:5], "little", signed=True))

    wait_scene(2)
    tap(0, 128)
    tap(0, 8)
    wait_scene(1)
    results = []
    for defender in defenders:
        name = ROSTER[defender][0]
        for attacker in (0, 1):
            attack_name = ROSTER[attacker][0]
            write("game_player", [attacker if attacker_port == 0 else defender])
            write("game_opponent", [defender if attacker_port == 0 else attacker])
            tap(0, 256)
            tap(1, 256)
            wait_scene(0)
            for button, strength in zip((2, 512, 256), "ABC"):
                reference = references[name][f"{attack_name}_{strength}"]
                expected = [(reaction["clip"], duration, pose, height, dx)
                            for reaction in reference["reactions"]
                            for duration, pose, height, dx in zip(reaction["durations"], reaction["poses"],
                                                               reaction["heights"], reaction["dx"])]
                tap(attacker_port, 8)
                write("game_prefight", [0, 0])
                api.frames(8)
                write("game", [48, 0])
                write("game", [66, 0], 10)
                forward = 128 if attacker_port == 0 else 64
                for buttons in (forward, 32, 32 | forward | button):
                    api.command(f"SET_INPUT {attacker_port} {buttons} 4")
                    api.frames(4)
                game = read("game", 20)
                actual = [record(read("ss4", 106)[playback_offset:])] if game[fighter_offset + 5] < 252 else []
                peak = game[fighter_offset + 6]
                # The fifth byte is dx: duration, pose and height have already
                # been stored when this watchpoint interrupts Ss4Load.
                api.command(f"WATCH SET 0 SRAM W {(symbols['ss4'] & 4095) + playback_offset + 4}")
                try:
                    for _ in range(len(expected) + 32):
                        api.command("WATCH HIT CLEAR")
                        api.command("RESUME")
                        api.wait()
                        playback = read("ss4", 106)[playback_offset:]
                        peak = max(peak, read("game", 20)[fighter_offset + 6])
                        current = record(playback)
                        if current[0] == 0:
                            if actual:
                                break
                            continue
                        actual.append(current)
                    else:
                        raise AssertionError(("Reaction never finished", attack_name, name, strength))
                finally:
                    api.command("WATCH CLEAR ALL")
                assert actual == expected, ("Arcade reaction mismatch", attack_name, name, strength, actual, expected)
                assert peak == reference["max_lift"], ("Incorrect launch height", attack_name, name, strength, peak, reference["max_lift"])
                api.frames(80)
                game = read("game", 20)
                assert 252-game[fighter_offset + 5] == reference["damage"], ("Damage mismatch", attack_name, name, strength, 252-game[fighter_offset + 5], reference["damage"])
                assert game[fighter_offset + 2] == 0 and game[fighter_offset + 6] == 0, ("Incomplete recovery", attack_name, name, strength, game.hex())
                assert read("camera_y") == b"\0" and read("history_camera_y", 2) == b"\0\0"
                assert read("audio_sfx_underruns", 2) == b"\0\0", (attack_name, name, strength, "SFX underrun")
                assert read("audio_music_underruns") == b"\0", (attack_name, name, strength, "Music underrun")
                assert read("walk_error") == b"\0"
                result = dict(attacker_port=attacker_port, attacker=attack_name, defender=name, strength=strength,
                              damage=252-game[fighter_offset + 5], max_lift=peak, arcade_records=len(actual))
                results.append(result)
                print("Verified arcade reaction", result, flush=True)
            tap(0, 4)
            wait_scene(1)
    return dict(passed=True, cases=results, hardware_tested=False)


if __name__ == "__main__":
    checks.exercise = exercise
    suffix = "-".join(os.environ.get("SAMSHO4_RISING_DEFENDERS", "all").split(","))
    port_suffix = "-port1" if os.environ.get("SAMSHO4_RISING_ATTACKER_PORT") == "1" else ""
    checks.main(f"rising-reaction-checks-{suffix}{port_suffix}.json")
