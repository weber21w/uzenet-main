"""Check arcade KO voices, visible victories, and preloaded automatic endings."""
import json
import os
import re
import struct

import check_samsho4 as checks

ROSTER = (
    "haohmaru", "genjuro", "kazuki", "jubei", "sogetsu", "kyoshiro", "ukyo",
    "shizumaru", "charlotte", "gaira", "hanzo", "amakusa", "zankuro",
)


def exercise(api, symbols):
    first_win=os.environ.get("SAMSHO4_PRESENTATION_FIRST")=="1"
    clips = {name: int(value) for name, value in re.findall(
        r"#define (SS4_\w+) (\d+)", (checks.OUT / "samsho4_combat_data.h").read_text())}
    manifest = json.loads((checks.ROOT / "assets/samsho4-dialogue.json").read_text())
    sounds = json.loads((checks.OUT / "sound-reference.json").read_text())

    def read(name, size=1):
        return api.memory("SRAM", symbols[name], size)

    def byte(name):
        return read(name)[0]

    def word(name):
        return int.from_bytes(read(name, 2), "little")

    def write(name, values, offset=0):
        address = (symbols[name] & 4095) + offset
        api.command(f"WRITE_MEM SRAM {address} " + " ".join(map(str, values)))

    def tap(port, buttons):
        # Loading preserves the held confirm button while input capture is
        # suspended. Publish its release after the scene becomes ready.
        api.command(f"SET_INPUT {port} 0 3")
        api.frames(4)
        api.command(f"SET_INPUT {port} {buttons} 3")
        api.frames(8)

    def wait_scene(menu):
        for _ in range(500):
            api.frames(10)
            assert byte("walk_error") in (0, 254, 255)
            if byte("walk_ready") == 1 and byte("walk_error") == 0 and byte("game_menu") == menu:
                return
        raise AssertionError(("Scene did not become ready", menu, byte("game_menu"), byte("walk_error")))

    wait_scene(2)
    tap(0, 128)
    tap(0, 8)
    wait_scene(1)
    final_holds=json.loads(re.search(r'ss4_final_holds\[\] FLASH=(.*);',(checks.OUT/'samsho4_combat_data.h').read_text())[1].replace('{','[').replace('}',']'))
    if first_win:final_holds=[clips["SS4_VICTORY_HOLD"]]*len(ROSTER)
    victories = {}
    for identity, name in enumerate(ROSTER):
        write("game_player", [identity])
        write("game_opponent", [identity])
        tap(0, 256)
        tap(1, 256)
        wait_scene(0)
        write("game_prefight", [0, 0])
        api.frames(4)
        saved=[read('ss4',106)[port*53+48] for port in (0,1)]
        for port in (0,1):write('ss4',[200],port*53+48)
        api.frames(30)
        rendered_samples=0
        actors = read("walk_actors", 16)
        palette = read("walk_palette", 16)
        for port in range(2):
            actor = actors[port * 8:(port + 1) * 8]
            address = int.from_bytes(actor[:4], "little")
            cache=read('frame_cache',28)[port*14:(port+1)*14]
            flags=cache[7];height=cache[4];width=cache[3]
            face=read('game',20)[port*10+4]
            delta=int.from_bytes(read('walk_cache',252)[248:252],'little')
            expected=int.from_bytes(cache[:3],'little')+(delta if port else 0)
            if face^bool(flags&8):expected+=height*(3 if flags&16 else width//2)
            if flags&16:expected|=0x80000000
            assert address==expected,(name,port,'Body descriptor flags',flags,address,expected)
            if address&0x80000000:
                address&=0xffffff
                rows=api.memory('SPIRAM',address,actor[5]*3)
                edges=api.memory('SRAM',symbols['bounds']+1024+port*256,actor[5]*2)
                pixels=bytearray()
                for y in range(actor[5]):
                    left,right=edges[y*2]//2,edges[y*2+1]//2
                    row=bytearray(actor[4]//2)
                    # Indexed body rows may omit transparent margins. The
                    # compositor reads only the live opaque bounds.
                    if right>left:
                        source=(address+int.from_bytes(rows[y*3:y*3+3],'little')+left)&0xffffff
                        row[left:right]=api.memory('SPIRAM',source,right-left)
                    pixels.extend(row)
            else:pixels = api.memory("SPIRAM", address, actor[4] * actor[5] // 2)
            colors = {palette[index] for value in pixels
                      for index in (value >> 4, value & 15) if index}
            assert len(colors) >= 4, (name, port, "Invalid costume palette", colors)
            scanrows=read('walk_scanrows',387)
            top=int.from_bytes(actor[7:8],'little',signed=True);left=actor[6]
            opaque=[]
            for y in range(actor[5]):
                if not 16<=top+y<128:continue
                for x in range(actor[4]):
                    value=pixels[y*(actor[4]//2)+x//2]
                    ink=(value&15) if x&1 else value>>4
                    if ink:opaque.append((x,y,ink))
            selected=opaque[::max(1,len(opaque)//32)][:32]
            commands=[]
            for x,y,ink in selected:
                row=(top+y-16+6)*3
                target=(scanrows[row]<<16)+int.from_bytes(scanrows[row+1:row+3],'big')+(left+x)//2
                commands.append(f'READ_MEM SPIRAM {target} 1')
            responses=[]
            for start in range(0,len(commands),8):responses.extend(api.commands(commands[start:start+8]))
            for (x,y,ink),response in zip(selected,responses):
                value=response['values'][0]
                actual=(value&15) if (left+x)&1 else value>>4
                assert actual==ink,(name,port,'Rendered body pixel',x,y,actual,ink,flags)
                rendered_samples+=1
        for port in (0,1):write('ss4',[saved[port]],port*53+48)
        if name == "zankuro":
            api.screenshot(checks.OUT / ("first-zankuro-palette.png" if first_win else "zankuro-palette-corrected.png"))

        # The normal heavy slash must produce the KO, its original voice,
        # and the winner's actual rendered poses. Seed one completed round.
        write("game", [48, 0], 0)
        write("game", [72, 0], 10)
        write("game", [1], 15)
        write("game", [0 if first_win else 1], 9)
        api.command("SET_INPUT 0 256 3")
        reference = json.loads((checks.OUT / f"{'' if first_win else 'final-'}victory-reference-{name}.json").read_text())
        heard = seen = False
        for _ in range(300):
            api.frames(4)
            game = read("game", 20)
            heard |= read("audio_sfx_current", 2)[1] == sounds["finish"]["defeat" if first_win else "final_defeat"][identity]
            if game[2] == 26:
                seen = True
                if first_win:write("game",[1],27)
            if seen:
                break
        assert heard, (name, "No defeat cue", read("audio_sfx_current", 2))
        assert seen, (name, "Victory did not start")
        playback = read("ss4", 53)
        actual = [(playback[0], int.from_bytes(playback[1:3], "little"))]
        watch_address = (symbols["ss4"] & 4095) + 2
        api.command(f"WATCH SET 0 SRAM W {watch_address}")
        try:
            for _ in range(len(reference["poses"]) + 2):
                api.command("WATCH HIT CLEAR")
                api.command("RESUME")
                api.wait()
                playback = read("ss4", 53)
                pose = int.from_bytes(playback[1:3], "little")
                if playback[45] == final_holds[identity]:
                    assert pose == reference["final_pose"], (name, "Incorrect final victory pose", pose)
                    break
                assert playback[45] != final_holds[identity], (name, "Victory interrupted", playback[45])
                actual.append((playback[0], pose))
            else:
                raise AssertionError((name, "Victory did not finish"))
        finally:
            api.command("WATCH CLEAR ALL")
        assert actual == list(zip(reference["durations"], reference["poses"])), (
            name, "Incomplete arcade victory", actual, reference)
        api.frames(100)
        assert read("cached_ids", 4)[:2] == reference["final_pose"].to_bytes(2, "little")
        assert read("walk_actions", 2)[0] == 26
        assert byte("game_menu") == 0
        assert read("audio_sfx_underruns", 2) == b"\0\0"
        assert byte("audio_music_underruns") == 0
        victories[name] = dict(rendered_body_pixels=rendered_samples,defeat_sound=sounds["finish"]["defeat" if first_win else "final_defeat"][identity],
                               complete_arcade_records=len(actual), arcade_fields=reference["fields"],
                               final_pose=reference["final_pose"])
        if name == "zankuro":
            api.screenshot(checks.OUT / ("first-zankuro-victory.png" if first_win else "zankuro-victory-corrected.png"))
        print("Verified victory", name, flush=True)
        tap(0, 4)
        wait_scene(1)

    if first_win:return dict(passed=True,first_win=True,victories=victories)
    endings = {}
    for identity, name in enumerate(ROSTER[:12]):
        write("game_player", [identity])
        write("game_opponent", [0])
        write("game_mode", [0])
        tap(0, 256)
        wait_scene(3)
        tap(0, 256)
        wait_scene(0)
        # Complete the last route entry through the normal SINGLE transition.
        write("ss4_single_battle", [len(manifest[name]["battle"]) - 1])
        write("game_prefight", [0, 0])
        write("game", [1], 27)
        wait_scene(4)
        assert byte("ss4_single_battle") == 0
        loads = word("walk_load_count")
        count = len(manifest[name]["ending"])
        for page in range(count):
            assert byte("ss4_single_battle") == page, (name, page, byte("ss4_single_battle"))
            api.frames(6)
            assert byte("super_bg") == 7 + page, (name, page, byte("super_bg"))
            assert word("walk_load_count") == loads
            if page == 0 and name == "haohmaru":
                api.screenshot(checks.OUT / "dialogue-native-ending.png")
                # Run a full reading interval without any controller input.
                api.frames(190)
            else:
                text = manifest[name]["ending"][page]["text"]
                duration = max(180, 120 + len(text.split()) * 22) if text else 180
                write("game", [(duration - 1) & 255, (duration - 1) >> 8], 20)
                api.frames(4)
            if page + 1 < count:
                assert byte("game_menu") == 4 and byte("ss4_single_battle") == page + 1, (
                    name, page, "Ending did not advance", read("game", 28).hex())
                assert word("walk_load_count") == loads
        wait_scene(1)
        endings[name] = dict(pages=count, preloaded=True, automatic=True)
        print("Verified full ending", name, count, flush=True)
    return dict(passed=True, victories=victories, endings=endings, hardware_tested=False)


if __name__ == "__main__":
    checks.exercise = exercise
    checks.main("first-victory-checks.json" if os.environ.get("SAMSHO4_PRESENTATION_FIRST")=="1" else "presentation-checks.json")
