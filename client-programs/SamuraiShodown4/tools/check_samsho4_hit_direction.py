"""Check back hits and projectile reactions independently of victim facing."""
import check_samsho4 as checks


def exercise(api, symbols):
    def read(name, size=1):
        return api.memory("SRAM", symbols[name], size)

    def write(name, values, offset=0):
        address = (symbols[name] & 4095) + offset
        api.command(f"WRITE_MEM SRAM {address} " + " ".join(map(str, values)))

    def wait_scene(menu):
        for _ in range(200):
            api.frames(10)
            if (read("game_menu") == bytes([menu]) and read("walk_ready") == b"\1"
                    and read("walk_error") == b"\0"):
                return
        raise AssertionError(("Scene did not become ready", menu))

    def tap(port, button):
        api.command(f"SET_INPUT {port} 0 4")
        api.frames(5)
        api.command(f"SET_INPUT {port} {button} 4")
        api.frames(10)

    def position(port):
        game = read("game", 20)
        return int.from_bytes(game[port * 10:port * 10 + 2], "little", signed=True)

    def reset():
        tap(0, 8)
        write("game_prefight", [0, 0])
        api.frames(8)

    wait_scene(2)
    tap(0, 128)
    tap(0, 8)
    wait_scene(1)
    write("game_player", [0])
    write("game_opponent", [0])
    tap(0, 256)
    tap(1, 256)
    wait_scene(0)
    cases = []
    for attacker in (0, 1):
        victim = attacker ^ 1
        for face in (0, 1):
            reset()
            write("game", [48, 0])
            write("game", [72, 0], 10)
            # A busy opponent can be struck from behind without auto-turning.
            # Freeze its idle sprite stream so it cannot produce a trade.
            write("game", [2], victim * 10 + 2)
            write("game", [face], victim * 10 + 4)
            write("ss4", [80], victim * 53 + 48)
            api.command(f"SET_INPUT {attacker} 2 4")
            for _ in range(90):
                api.frames(1)
                if read("game", 20)[victim * 10 + 5] < 252:
                    break
            else:
                raise AssertionError(("No melee hit", attacker, face))
            start = position(victim)
            api.frames(25)
            end = position(victim)
            assert (end - start) * (1 if attacker == 0 else -1) > 0, (
                "Incorrect melee recoil", attacker, face, start, end)
            cases.append(dict(attacker=attacker, victim_facing=face, start=start, end=end))

    for face in (0, 1):
        reset()
        write("game", [48, 0])
        write("game", [100, 0], 10)
        write("game", [2], 12)
        write("game", [face], 14)
        write("ss4", [250], 101)
        for buttons in (32, 160, 128 | 2):
            api.command(f"SET_INPUT 0 {buttons} 4")
            api.frames(4)
        for _ in range(60):
            api.frames(1)
            if read("game", 34)[31]:
                break
        else:
            raise AssertionError(("Tornado did not spawn", face))
        # The launched projectile retains its origin when its caster crosses.
        write("game", [120, 0])
        for _ in range(100):
            api.frames(1)
            if read("game", 20)[15] < 252:
                break
        else:
            raise AssertionError(("Tornado did not hit", face))
        start = position(1)
        api.frames(15)
        end = position(1)
        # The original arcade tornado pulls its target inward.
        assert end < start, ("Incorrect tornado pull", face, start, end)
        cases.append(dict(projectile=True, caster_crossed=True,
                          victim_facing=face, start=start, end=end))
    return dict(passed=True, cases=cases, hardware_tested=False)


if __name__ == "__main__":
    checks.exercise = exercise
    checks.main("hit-direction-checks.json")
