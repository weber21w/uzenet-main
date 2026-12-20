"""Decode original room maps, colors, rectangle records and interaction probes.

Runtime routines read these source addresses through the cached PRG. Separate
typed build products provide provenance/validation, without adding SD files.
"""
import json


def extract_room_data(rom):
    def byte(address):
        if not 0x8000 <= address < 0x10000: raise ValueError(f"Room data pointer {address:04x}")
        return rom.prg[address-0x8000]
    def word(address): return byte(address) | byte(address+1) << 8
    def span(start, end): return rom.prg[start-0x8000:end-0x8000]
    rectangles = []
    for pointer in sorted({word(0xc774+index*2) for index in range(33)}):
        command = byte(pointer)
        if command < 25: width, height = command//5+1, command%5+1
        else: width, height = {25:(2,6),26:(1,6),27:(2,7),28:(1,7)}[command]
        rectangles.append({"source":pointer,"end_exclusive":pointer+1+width*height,
                           "command":command,"width":width,"height":height})
    assert rectangles[0]["source"] == 0xc7b6 and rectangles[-1]["end_exclusive"] == 0xc914
    assert all(a["end_exclusive"] == b["source"] for a,b in zip(rectangles,rectangles[1:])), "Room rectangle gaps/overlap"
    color_starts = sorted({word(0xc3a1+index*2) for index in range(8)})+[0xc539]
    level_starts = sorted({word(0xc105+index*2) for index in range(8)})
    assert level_starts == list(range(0xc115,0xc345,70))
    levels = []
    for index in range(8):
        pointer, colors = word(0xc105+index*2), word(0xc3a1+index*2)
        color_end = color_starts[color_starts.index(colors)+1]
        cells = []
        for cell in range(70):
            layout = byte(pointer+cell)
            assert layout < 121
            if not layout: continue
            assert colors+cell < color_end, "Active room exceeds its palette map"
            assert byte(colors+cell) <= 63
            cells.append({"index":cell,"x":cell%35%7,"y":cell%35//7,"floor":cell//35,
                          "layout":layout,"layout_flags":word(0xc013+layout*2),"palette_code":byte(colors+cell)})
        levels.append({"level":index,"source":pointer,"palette_source":colors,"palette_end_exclusive":color_end,
                       "exit_index":byte(0xcba7+index),"active_cells":cells})
    spawn_starts = sorted({word(0x9944+index*2) for index in range(8)})
    assert spawn_starts == list(range(0x9954,0x9974,4))
    spawns = []
    for index in range(8):
        pointer = word(0x9944+index*2)
        players = [{"x":byte(pointer+offset),"y":byte(pointer+offset+1),"floor":0} for offset in (0,2)]
        active = {row["index"] for row in levels[index]["active_cells"]}
        assert all(p["x"]+p["y"]*7 in active for p in players), "Spawn points outside active rooms"
        spawns.append({"level":index,"source":pointer,"players":players})
    probes = []
    for pointer in sorted({word(0x9791+index*2) for index in range(15)}):
        start, cells = pointer, []
        while byte(pointer) != 0x80:
            if len(cells) > 64: raise ValueError("Unterminated room interaction probe")
            cells.append([byte(pointer),byte(pointer+1)])
            pointer += 2
        probes.append({"source":start,"end_exclusive":pointer+1,"cells":cells})
    assert probes[0]["source"] == 0x97af and probes[-1]["end_exclusive"] == 0x9877
    assert all(a["end_exclusive"] == b["source"] for a,b in zip(probes,probes[1:])), "Probe gaps/overlap"
    ranges = {
        "layout-flags.bin":(0xc013,0xc105), "level-map-pointers.bin":(0xc105,0xc115),
        "level-maps.bin":(0xc115,0xc345), "palette-map-pointers.bin":(0xc3a1,0xc3b1),
        "palette-maps.bin":(0xc3b1,0xc539), "object-positions.bin":(0xc722,0xc742),
        "object-pointers.bin":(0xc774,0xc7b6), "object-records.bin":(0xc7b6,0xc914),
        "probe-offsets.bin":(0x9789,0x9791), "probe-pointers.bin":(0x9791,0x97af),
        "probe-records.bin":(0x97af,0x9877), "spawn-pointers.bin":(0x9944,0x9954),
        "spawn-records.bin":(0x9954,0x9974), "arrival-positions.bin":(0xccdc,0xcce4)}
    metadata = {"source_ranges":{name:{"start":start,"end_exclusive":end} for name,(start,end) in ranges.items()},
                "levels":levels,"rectangles":rectangles,"interaction_probes":probes,"player_spawns":spawns,
                "object_commands":[{"command":index,"source":word(0xc774+min(index,32)*2),
                                    "position_pair_source":0xc722+2*(12 if index == 32 else index & 15)} for index in range(33)]}
    files = {"rooms/"+name:span(start,end) for name,(start,end) in ranges.items()}
    files["rooms/metadata.json"] = (json.dumps(metadata,indent=2)+"\n").encode()
    summary = {"levels":8,"grid_cells_per_level":70,"active_rooms":sum(len(row["active_cells"]) for row in levels),
               "layout_flag_records":121,"object_directory_entries":33,"unique_rectangle_records":len(rectangles),
               "interaction_probe_records":len(probes),"player_spawn_records":len(spawns),"arrival_positions":4}
    return files, summary
