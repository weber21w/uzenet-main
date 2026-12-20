#!/usr/bin/env python3
"""Run the supplied ROM in isolated FCEUX/Xvfb for verification only.

Normal assets use ROM decoders, with no screenshot or state-file dependency.
"""
import argparse
import collections
import csv
import json
import os
import select
import shutil
import statistics
import subprocess
import time
from pathlib import Path
from hashlib import sha256
from rom import ROOT, Rom, source_rom, write_if_changed


def main(args):
    source = source_rom()
    rom = Rom.read(source)
    mode = "reference-ai" if args.ai else "reference-time-expiry" if args.time_expiry else "reference-action-engine" if args.action_engine else "reference-respawn" if args.respawn else "reference-combat" if args.combat else "reference-item-interactions" if args.item_interactions else "reference-transitions" if args.transitions else "reference-mechanisms" if args.mechanisms else "reference-player-actions" if args.player_actions else "reference-player-updates" if args.player_updates else "reference-menu" if args.menu else "reference-setup" if args.setup else "reference-world-items" if args.world_items else "reference-interactions" if args.interactions else "reference-scheduler" if args.scheduler else "reference"
    out = Path(args.output).resolve() if args.output else ROOT / "data" / mode
    out.mkdir(parents=True, exist_ok=True)
    fceux = Path(args.fceux).resolve()
    xvfb = Path(args.xvfb or shutil.which("Xvfb") or ROOT / "data/reference/host-tools/unpacked/usr/bin/Xvfb").resolve()
    if not xvfb.is_file():
        raise FileNotFoundError("Provide --xvfb /path/to/Xvfb for an isolated reference display")
    shim = out / "realpath.so"
    subprocess.run(["cc", "-shared", "-fPIC", "-Wall", "-Wextra", "-Werror",
                    str(ROOT / "tools/fceux_realpath.c"), "-o", str(shim)], check=True)
    lua = '''local root=ROOT_LITERAL
local trace=assert(io.open(root..'calls.csv','w'))
trace:write('frame,pc,a,x,y,nmi_counter,cycles\\n')
-- https://fceux.com/web/help/LuaFunctionsList.html (debugger cycle counter).
local helpers=assert(io.open(root..'helpers.bin','wb'))
helpers:write('SPYREF01')
local pending={}
local kinds={[0x8950]=0,[0x89B9]=1,[0xE050]=4,[0xDA55]=5,[0xDAAC]=6}
local function ram()
 local bytes={}
 for a=0,2047 do bytes[#bytes+1]=string.char(memory.readbyte(a)) end
 return table.concat(bytes)
end
local function le(value,n)
 local bytes={}
 for i=1,n do bytes[i]=string.char(value%256);value=math.floor(value/256) end
 return table.concat(bytes)
end
local counts={}
for _,address in ipairs({0x8066,0x80A6,0x82E7,0x8341,0x8950,0x89B9,0x8F37,0x9A43,0x9A52,0x9AF8,0xE050,0xDA55,0xDAAC}) do
 local pc=address
 counts[pc]=0
 memory.registerexec(pc,function()
  counts[pc]=counts[pc]+1
  if counts[pc]<=50000 then
   trace:write(string.format('%d,%04X,%d,%d,%d,%d,%d\\n',emu.framecount(),pc,memory.getregister('a'),memory.getregister('x'),memory.getregister('y'),memory.readbyte(0x0C),debugger.getcyclescount()))
  end
  if kinds[pc] and counts[pc]%5==0 then
   pending[pc]={before=ram(),frame=emu.framecount(),cycles=debugger.getcyclescount()}
  end
 end)
end
for pc,entry in pairs({[0x9B0B]=0x8950,[0x9B3C]=0x89B9,[0x9AFE]=0xE050,[0x9B0F]=0xDA55,[0x9B51]=0xDAAC}) do
 local address,source=pc,entry
 memory.registerexec(address,function()
  local record=pending[source]
  if record then
   local after=ram()
   -- These routines do not change $0C. Exclude NMI-interleaved calls
   -- from this routine-only fixture rather than claiming their NMI effects.
   if record.before:byte(13)==after:byte(13) then
    helpers:write(string.char(kinds[source])..le(record.frame,4)..le(record.cycles,4)..record.before..after)
   end
   pending[source]=nil
  end
 end)
end
local function dump(path,read,count)
 local f=assert(io.open(root..path,'wb'))
 for a=0,count-1 do f:write(string.char(read(a))) end
 f:close()
end
local function shot(name)
 dump(name..'.cpu',memory.readbyte,65536)
 dump(name..'.ppu',ppu.readbyte,16384)
 gui.savescreenshotas(root..name..'.png')
end
local function frames(n,pad)
 for i=1,n do joypad.set(1,pad or {});joypad.set(2,{});emu.frameadvance() end
end
emu.speedmode('maximum')
frames(300);shot('title')
frames(20,{start=true});frames(180);shot('after-start')
frames(20,{start=true});frames(180);shot('after-second-start')
frames(20,{A=true});frames(120);shot('after-a')
frames(120,{right=true});shot('right-120')
frames(120,{down=true});shot('down-120')
frames(120,{left=true});shot('left-120')
-- The frontend services the queued final screenshot on the next frame.
frames(1)
trace:close()
helpers:close()
local countsfile=assert(io.open(root..'counts.txt','w'))
for pc,count in pairs(counts) do countsfile:write(string.format('%04X %d\\n',pc,count)) end
countsfile:close()
local f=assert(io.open(root..'done','w'));f:write('complete');f:close()
emu.pause()
'''.replace("ROOT_LITERAL", json.dumps(str(out) + "/"))
    if args.scheduler:
        # Hooks join the existing callback so FCEUX's one-callback-per-address
        # API cannot silently replace helper capture or the ordinary trace.
        scheduler = (ROOT / "tools/reference_scheduler.lua").read_text()
        lua = lua.replace("local pending={}", "local pending={}\n"+scheduler)
        lua = lua.replace("0xDAAC}) do", "0xDAAC,0x80A4,0x80EE,0x8F64,0x8FF2,0x8FF8,0x9104,0x910E,0x930C,0x930B,0x9AC9}) do")
        lua = lua.replace("if counts[pc]<=50000 then", "if counts[pc]<=50000 then\n   scheduler_event(pc)")
        lua = lua.replace("trace:close()", "scheduler_close()\ntrace:close()")
    if args.interactions:
        entries = {0x975a,0x96f6,0x96be,0x96b3,0x98f5,0x9933,0x9990,0x99a5,0x9974,0x8d6e,0xcc84,0xccc9,0xcce4}
        coverage = json.loads((ROOT / "data/analysis/coverage.json").read_text())
        assert coverage["rom_sha256"] == rom.digest
        returns = {row["from"]+3 for row in coverage["edges"] if row["kind"]=="jsr" and row["to"] in entries}
        hook = (ROOT / "tools/reference_interactions.lua").read_text()
        hook = hook.replace("INTERACTION_ENTRIES_LITERAL", "{"+",".join(f"[0x{pc:04X}]=true" for pc in sorted(entries))+"}")
        lua = lua.replace("local pending={}", "local pending={}\n"+hook)
        existing = {0x8066,0x80a6,0x82e7,0x8341,0x8950,0x89b9,0x8f37,0x9a43,0x9a52,0x9af8,0xe050,0xda55,0xdaac}
        extra = ",".join(f"0x{pc:04X}" for pc in sorted((entries|returns)-existing))
        lua = lua.replace("0xDAAC}) do", "0xDAAC,"+extra+"}) do")
        lua = lua.replace("counts[pc]=counts[pc]+1", "counts[pc]=counts[pc]+1\n  interaction_event(pc)")
        lua = lua.replace("trace:close()", "interaction_close()\ntrace:close()")
    if args.world_items:
        from check_world_items import FUNCTIONS
        entries = {f[0] for f in FUNCTIONS[:13]}
        coverage = json.loads((ROOT / "data/analysis/coverage.json").read_text())
        assert coverage["rom_sha256"] == rom.digest
        returns = {row["from"]+3 for row in coverage["edges"] if row["kind"]=="jsr" and row["to"] in entries}
        hook = (ROOT / "tools/reference_world_items.lua").read_text()
        hook = hook.replace("WORLD_ENTRIES_LITERAL", "{"+",".join(f"[0x{pc:04X}]=true" for pc in sorted(entries))+"}")
        lua = lua.replace("local pending={}", "local pending={}\n"+hook)
        existing = {0x8066,0x80a6,0x82e7,0x8341,0x8950,0x89b9,0x8f37,0x9a43,0x9a52,0x9af8,0xe050,0xda55,0xdaac}
        extra = ",".join(f"0x{pc:04X}" for pc in sorted((entries|returns)-existing))
        lua = lua.replace("0xDAAC}) do", "0xDAAC,"+extra+"}) do")
        lua = lua.replace("counts[pc]=counts[pc]+1", "counts[pc]=counts[pc]+1\n  world_event(pc)")
        lua = lua.replace("trace:close()", "world_close()\ntrace:close()")
    if args.setup:
        from check_setup import FUNCTIONS
        coverage = json.loads((ROOT / "data/analysis/coverage.json").read_text())
        assert coverage["rom_sha256"] == rom.digest
        jsr_targets = {r["to"] for r in coverage["edges"] if r["kind"]=="jsr"}
        entries = {f[0] for f in FUNCTIONS} & jsr_targets
        returns = {row["from"]+3 for row in coverage["edges"] if row["kind"]=="jsr" and row["to"] in entries}
        hook = (ROOT / "tools/reference_setup.lua").read_text()
        hook = hook.replace("SETUP_ENTRIES_LITERAL", "{"+",".join(f"[0x{pc:04X}]=true" for pc in sorted(entries))+"}")
        lua = lua.replace("local pending={}", "local pending={}\n"+hook)
        existing = {0x8066,0x80a6,0x82e7,0x8341,0x8950,0x89b9,0x8f37,0x9a43,0x9a52,0x9af8,0xe050,0xda55,0xdaac}
        extra = ",".join(f"0x{pc:04X}" for pc in sorted((entries|returns)-existing))
        lua = lua.replace("0xDAAC}) do", "0xDAAC,"+extra+"}) do")
        lua = lua.replace("counts[pc]=counts[pc]+1", "counts[pc]=counts[pc]+1\n  setup_event(pc)")
        lua = lua.replace("trace:close()", "setup_close()\ntrace:close()")
    if args.player_updates:
        from check_player_update import FUNCTIONS
        coverage = json.loads((ROOT / "data/analysis/coverage.json").read_text())
        assert coverage["rom_sha256"] == rom.digest
        entries = {f[0] for f in FUNCTIONS}
        returns = {r["from"]+3 for r in coverage["edges"] if r["kind"]=="jsr" and r["to"] in entries}
        hook = (ROOT / "tools/reference_player_updates.lua").read_text()
        hook = hook.replace("PLAYER_ENTRIES_LITERAL", "{"+",".join(f"[0x{pc:04X}]=true" for pc in sorted(entries))+"}")
        lua = lua.replace("local pending={}", "local pending={}\n"+hook)
        existing = {0x8066,0x80a6,0x82e7,0x8341,0x8950,0x89b9,0x8f37,0x9a43,0x9a52,0x9af8,0xe050,0xda55,0xdaac}
        extra = ",".join(f"0x{pc:04X}" for pc in sorted((entries|returns)-existing))
        lua = lua.replace("0xDAAC}) do", "0xDAAC,"+extra+"}) do")
        lua = lua.replace("counts[pc]=counts[pc]+1", "counts[pc]=counts[pc]+1\n  player_event(pc)")
        lua = lua.replace("trace:close()", "player_close()\ntrace:close()")
    if args.ai:
        from check_ai import FUNCTIONS
        coverage = json.loads((ROOT / "data/analysis/coverage.json").read_text())
        assert coverage["rom_sha256"] == rom.digest
        entries = {f[0] for f in FUNCTIONS}
        returns = {r["from"]+3 for r in coverage["edges"] if r["kind"]=="jsr" and r["to"] in entries}
        hook = (ROOT / "tools/reference_ai.lua").read_text()
        hook = hook.replace("PLAYER_ENTRIES_LITERAL", "{"+",".join(f"[0x{pc:04X}]=true" for pc in sorted(entries))+"}")
        lua = lua.replace("local pending={}", "local pending={}\n"+hook)
        existing = {0x8066,0x80a6,0x82e7,0x8341,0x8950,0x89b9,0x8f37,0x9a43,0x9a52,0x9af8,0xe050,0xda55,0xdaac}
        extra = ",".join(f"0x{pc:04X}" for pc in sorted((entries|returns)-existing))
        lua = lua.replace("0xDAAC}) do", "0xDAAC,"+extra+"}) do")
        lua = lua.replace("counts[pc]=counts[pc]+1", "counts[pc]=counts[pc]+1\n  player_event(pc)")
        lua = lua.replace("trace:close()", "player_close()\ntrace:close()")
    if args.player_actions:
        from check_player_actions import FUNCTIONS
        coverage = json.loads((ROOT / "data/analysis/coverage.json").read_text())
        assert coverage["rom_sha256"] == rom.digest
        entries = {f[0] for f in FUNCTIONS}
        returns = {r["from"]+3 for r in coverage["edges"] if r["kind"]=="jsr" and r["to"] in entries}
        hook = (ROOT / "tools/reference_player_actions.lua").read_text()
        hook = hook.replace("PLAYER_ENTRIES_LITERAL", "{"+",".join(f"[0x{pc:04X}]=true" for pc in sorted(entries))+"}")
        lua = lua.replace("local pending={}", "local pending={}\n"+hook)
        existing = {0x8066,0x80a6,0x82e7,0x8341,0x8950,0x89b9,0x8f37,0x9a43,0x9a52,0x9af8,0xe050,0xda55,0xdaac}
        extra = ",".join(f"0x{pc:04X}" for pc in sorted((entries|returns)-existing))
        lua = lua.replace("0xDAAC}) do", "0xDAAC,"+extra+"}) do")
        lua = lua.replace("counts[pc]=counts[pc]+1", "counts[pc]=counts[pc]+1\n  player_event(pc)")
        lua = lua.replace("trace:close()", "player_close()\ntrace:close()")
    if args.mechanisms:
        from check_mechanisms import FUNCTIONS
        coverage = json.loads((ROOT / "data/analysis/coverage.json").read_text())
        assert coverage["rom_sha256"] == rom.digest
        entries = {f[0] for f in FUNCTIONS}
        returns = {r["from"]+3 for r in coverage["edges"] if r["kind"]=="jsr" and r["to"] in entries}
        hook = (ROOT / "tools/reference_mechanisms.lua").read_text()
        hook = hook.replace("PLAYER_ENTRIES_LITERAL", "{"+",".join(f"[0x{pc:04X}]=true" for pc in sorted(entries))+"}")
        lua = lua.replace("local pending={}", "local pending={}\n"+hook)
        existing = {0x8066,0x80a6,0x82e7,0x8341,0x8950,0x89b9,0x8f37,0x9a43,0x9a52,0x9af8,0xe050,0xda55,0xdaac}
        extra = ",".join(f"0x{pc:04X}" for pc in sorted((entries|returns)-existing))
        lua = lua.replace("0xDAAC}) do", "0xDAAC,"+extra+"}) do")
        lua = lua.replace("counts[pc]=counts[pc]+1", "counts[pc]=counts[pc]+1\n  player_event(pc)")
        lua = lua.replace("trace:close()", "player_close()\ntrace:close()")
    if args.transitions:
        from check_transitions import FUNCTIONS
        coverage = json.loads((ROOT / "data/analysis/coverage.json").read_text())
        assert coverage["rom_sha256"] == rom.digest
        entries = {f[0] for f in FUNCTIONS}
        returns = {r["from"]+3 for r in coverage["edges"] if r["kind"]=="jsr" and r["to"] in entries}
        hook = (ROOT / "tools/reference_transitions.lua").read_text()
        hook = hook.replace("PLAYER_ENTRIES_LITERAL", "{"+",".join(f"[0x{pc:04X}]=true" for pc in sorted(entries))+"}")
        lua = lua.replace("local pending={}", "local pending={}\n"+hook)
        existing = {0x8066,0x80a6,0x82e7,0x8341,0x8950,0x89b9,0x8f37,0x9a43,0x9a52,0x9af8,0xe050,0xda55,0xdaac}
        extra = ",".join(f"0x{pc:04X}" for pc in sorted((entries|returns)-existing))
        lua = lua.replace("0xDAAC}) do", "0xDAAC,"+extra+"}) do")
        lua = lua.replace("counts[pc]=counts[pc]+1", "counts[pc]=counts[pc]+1\n  player_event(pc)")
        lua = lua.replace("trace:close()", "player_close()\ntrace:close()")
    if args.time_expiry:
        from check_time_expiry import FUNCTIONS
        coverage = json.loads((ROOT / "data/analysis/coverage.json").read_text())
        assert coverage["rom_sha256"] == rom.digest
        entries = {f[0] for f in FUNCTIONS}
        returns = {r["from"]+3 for r in coverage["edges"] if r["kind"]=="jsr" and r["to"] in entries}
        hook = (ROOT / "tools/reference_time_expiry.lua").read_text()
        hook = hook.replace("PLAYER_ENTRIES_LITERAL", "{"+",".join(f"[0x{pc:04X}]=true" for pc in sorted(entries))+"}")
        lua = lua.replace("local pending={}", "local pending={}\n"+hook)
        existing = {0x8066,0x80a6,0x82e7,0x8341,0x8950,0x89b9,0x8f37,0x9a43,0x9a52,0x9af8,0xe050,0xda55,0xdaac}
        extra = ",".join(f"0x{pc:04X}" for pc in sorted((entries|returns|{0xd159,0xd1c8,0xd1ec,0xd210})-existing))
        lua = lua.replace("0xDAAC}) do", "0xDAAC,"+extra+"}) do")
        lua = lua.replace("counts[pc]=counts[pc]+1", "counts[pc]=counts[pc]+1\n  player_event(pc)")
        lua = lua.replace("trace:close()", "player_close()\ntrace:close()")
    if args.action_engine:
        from check_action_engine import FUNCTIONS
        coverage = json.loads((ROOT / "data/analysis/coverage.json").read_text())
        assert coverage["rom_sha256"] == rom.digest
        entries = {f[0] for f in FUNCTIONS}
        returns = {r["from"]+3 for r in coverage["edges"] if r["kind"]=="jsr" and r["to"] in entries}
        hook = (ROOT / "tools/reference_action_engine.lua").read_text()
        hook = hook.replace("PLAYER_ENTRIES_LITERAL", "{"+",".join(f"[0x{pc:04X}]=true" for pc in sorted(entries))+"}")
        lua = lua.replace("local pending={}", "local pending={}\n"+hook)
        existing = {0x8066,0x80a6,0x82e7,0x8341,0x8950,0x89b9,0x8f37,0x9a43,0x9a52,0x9af8,0xe050,0xda55,0xdaac}
        extra = ",".join(f"0x{pc:04X}" for pc in sorted((entries|returns|{0xd159,0xd1c8,0xd1ec,0xd210})-existing))
        lua = lua.replace("0xDAAC}) do", "0xDAAC,"+extra+"}) do")
        lua = lua.replace("counts[pc]=counts[pc]+1", "counts[pc]=counts[pc]+1\n  player_event(pc)")
        lua = lua.replace("trace:close()", "player_close()\ntrace:close()")
    if args.respawn:
        from check_respawn import FUNCTIONS
        coverage = json.loads((ROOT / "data/analysis/coverage.json").read_text())
        assert coverage["rom_sha256"] == rom.digest
        entries = {f[0] for f in FUNCTIONS}
        returns = {r["from"]+3 for r in coverage["edges"] if r["kind"]=="jsr" and r["to"] in entries}
        hook = (ROOT / "tools/reference_respawn.lua").read_text()
        hook = hook.replace("PLAYER_ENTRIES_LITERAL", "{"+",".join(f"[0x{pc:04X}]=true" for pc in sorted(entries))+"}")
        lua = lua.replace("local pending={}", "local pending={}\n"+hook)
        existing = {0x8066,0x80a6,0x82e7,0x8341,0x8950,0x89b9,0x8f37,0x9a43,0x9a52,0x9af8,0xe050,0xda55,0xdaac}
        extra = ",".join(f"0x{pc:04X}" for pc in sorted((entries|returns)-existing))
        lua = lua.replace("0xDAAC}) do", "0xDAAC,"+extra+"}) do")
        lua = lua.replace("counts[pc]=counts[pc]+1", "counts[pc]=counts[pc]+1\n  player_event(pc)")
        lua = lua.replace("trace:close()", "player_close()\ntrace:close()")
    if args.combat:
        from check_combat import FUNCTIONS
        coverage = json.loads((ROOT / "data/analysis/coverage.json").read_text())
        assert coverage["rom_sha256"] == rom.digest
        entries = {f[0] for f in FUNCTIONS}
        returns = {r["from"]+3 for r in coverage["edges"] if r["kind"]=="jsr" and r["to"] in entries}
        hook = (ROOT / "tools/reference_combat.lua").read_text()
        hook = hook.replace("PLAYER_ENTRIES_LITERAL", "{"+",".join(f"[0x{pc:04X}]=true" for pc in sorted(entries))+"}")
        lua = lua.replace("local pending={}", "local pending={}\n"+hook)
        existing = {0x8066,0x80a6,0x82e7,0x8341,0x8950,0x89b9,0x8f37,0x9a43,0x9a52,0x9af8,0xe050,0xda55,0xdaac}
        extra = ",".join(f"0x{pc:04X}" for pc in sorted((entries|returns)-existing))
        lua = lua.replace("0xDAAC}) do", "0xDAAC,"+extra+"}) do")
        lua = lua.replace("counts[pc]=counts[pc]+1", "counts[pc]=counts[pc]+1\n  player_event(pc)")
        lua = lua.replace("trace:close()", "player_close()\ntrace:close()")
    if args.item_interactions:
        from check_item_interactions import FUNCTIONS
        coverage = json.loads((ROOT / "data/analysis/coverage.json").read_text())
        assert coverage["rom_sha256"] == rom.digest
        entries = {f[0] for f in FUNCTIONS}
        returns = {r["from"]+3 for r in coverage["edges"] if r["kind"]=="jsr" and r["to"] in entries}
        hook = (ROOT / "tools/reference_item_interactions.lua").read_text()
        hook = hook.replace("PLAYER_ENTRIES_LITERAL", "{"+",".join(f"[0x{pc:04X}]=true" for pc in sorted(entries))+"}")
        lua = lua.replace("local pending={}", "local pending={}\n"+hook)
        existing = {0x8066,0x80a6,0x82e7,0x8341,0x8950,0x89b9,0x8f37,0x9a43,0x9a52,0x9af8,0xe050,0xda55,0xdaac}
        extra = ",".join(f"0x{pc:04X}" for pc in sorted((entries|returns)-existing))
        lua = lua.replace("0xDAAC}) do", "0xDAAC,"+extra+"}) do")
        lua = lua.replace("counts[pc]=counts[pc]+1", "counts[pc]=counts[pc]+1\n  player_event(pc)")
        lua = lua.replace("trace:close()", "player_close()\ntrace:close()")
    if args.menu:
        from check_menu import FUNCTIONS
        coverage = json.loads((ROOT / "data/analysis/coverage.json").read_text())
        assert coverage["rom_sha256"] == rom.digest
        jsr_targets = {r["to"] for r in coverage["edges"] if r["kind"]=="jsr"}
        entries = {f[0] for f in FUNCTIONS} & jsr_targets
        returns = {row["from"]+3 for row in coverage["edges"] if row["kind"]=="jsr" and row["to"] in entries}
        hook = (ROOT / "tools/reference_menu.lua").read_text()
        hook = hook.replace("MENU_ENTRIES_LITERAL", "{"+",".join(f"[0x{pc:04X}]=true" for pc in sorted(entries))+"}")
        lua = lua.replace("local pending={}", "local pending={}\n"+hook)
        existing = {0x8066,0x80a6,0x82e7,0x8341,0x8950,0x89b9,0x8f37,0x9a43,0x9a52,0x9af8,0xe050,0xda55,0xdaac}
        extra = ",".join(f"0x{pc:04X}" for pc in sorted((entries|returns)-existing))
        lua = lua.replace("0xDAAC}) do", "0xDAAC,"+extra+"}) do")
        lua = lua.replace("counts[pc]=counts[pc]+1", "counts[pc]=counts[pc]+1\n  menu_event(pc)")
        lua = lua.replace("trace:close()", "menu_close()\ntrace:close()")
        pulse = "\n".join("frames(12,{"+button+"=true});frames(8)" for button in ("right","down","select","left","up"))
        lua = lua.replace("frames(20,{start=true});frames(180);shot('after-second-start')", pulse+"\nframes(20,{start=true});frames(180);shot('after-second-start')")
    write_if_changed(out / "capture.lua", lua)
    (out / "done").unlink(missing_ok=True)
    names = ("title", "after-start", "after-second-start", "after-a", "right-120", "down-120", "left-120")
    for name in names:
        for extension in ("cpu", "ppu", "png"):
            (out / f"{name}.{extension}").unlink(missing_ok=True)
    shutil.copyfile(source, out / "source.nes")
    process = display = None
    with (out / "xvfb.log").open("w") as xlog, (out / "fceux.log").open("w") as log:
        try:
            display = subprocess.Popen([str(xvfb), "-displayfd", "1", "-screen", "0", "800x600x24",
                                         "-nolisten", "tcp"], stdout=subprocess.PIPE, stderr=xlog)
            if not select.select([display.stdout], [], [], 5)[0]:
                raise TimeoutError("Private Xvfb display startup")
            number = display.stdout.readline().decode().strip()
            if not number.isdecimal():
                raise RuntimeError("Private Xvfb failed; inspect reference log")
            env = dict(os.environ, DISPLAY=":"+number, QT_QPA_PLATFORM="xcb", SDL_VIDEODRIVER="x11",
                       LD_PRELOAD=str(shim))
            process = subprocess.Popen([str(fceux), "--no-config", "1", "--sound", "0", "--pal", "0",
                                        "--loadlua", str(out / "capture.lua"), str(out / "source.nes")],
                                       cwd=out, env=env, stdout=log, stderr=log)
            deadline = time.monotonic() + 45
            while time.monotonic() < deadline and not (out / "done").exists():
                if process.poll() is not None:
                    raise RuntimeError("FCEUX exited before capture completion; inspect reference log")
                time.sleep(.05)
            if not (out / "done").exists():
                raise TimeoutError("FCEUX reference capture")
        finally:
            if process is not None and process.poll() is None:
                process.kill()
                process.wait(timeout=5)
            if display is not None:
                display.terminate()
                display.wait(timeout=5)
                display.stdout.close()
    counts = {pc: int(count) for line in (out / "counts.txt").read_text().splitlines()
              for pc, count in [line.split()]}
    rows = list(csv.DictReader((out / "calls.csv").open()))
    iterations = [int(row["frame"]) for row in rows if row["pc"] == "9A52"]
    gaps = collections.Counter(b-a for a, b in zip(iterations, iterations[1:]))
    helpers = (out / "helpers.bin").read_bytes()
    assert helpers[:8] == b"SPYREF01" and (len(helpers)-8) % 4105 == 0
    report = {"rom_sha256": rom.digest, "emulator": str(fceux), "region": "NTSC",
              "source": "fresh reset, scripted pads; not a user-supplied capture",
              "routine_entry_counts": counts, "input_plan": ["idle 300", "Start 20, idle 180",
              "Start 20, idle 180", "A 20, idle 120", "Right 120", "Down 120", "Left 120"],
              "compatibility": "process-local bounds-checked realpath wrapper for old Linux FCEUX"}
    report["game_loop_frame_gaps"] = dict(sorted(gaps.items()))
    cycles = [int(row["cycles"]) for row in rows if row["pc"] == "9A52"]
    intervals = [b-a for a, b in zip(cycles, cycles[1:])]
    report["game_loop_original_cpu_cycles"] = {"minimum": min(intervals), "maximum": max(intervals),
                                               "median": statistics.median(intervals)}
    report["captured_helper_calls_without_nmi_interleave"] = (len(helpers)-8)//4105
    report["helper_capture_sha256"] = sha256(helpers).hexdigest()
    report["emulator_sha256"] = sha256(fceux.read_bytes()).hexdigest()
    report["captures"] = {f"{name}.{extension}": sha256((out / f"{name}.{extension}").read_bytes()).hexdigest()
                          for name in names for extension in ("cpu", "ppu", "png")}
    if args.scheduler:
        video = (out / "video.bin").read_bytes()
        assert video[:8] == b"SPYPPU01" and (len(video)-8) % 8266 == 0
        report["video_update_captures"] = (len(video)-8)//8266
        report["video_capture_sha256"] = sha256(video).hexdigest()
        report["scheduler_trace_sha256"] = sha256((out / "scheduler.csv").read_bytes()).hexdigest()
        report["scheduler_hook_sha256"] = sha256((ROOT / "tools/reference_scheduler.lua").read_bytes()).hexdigest()
    if args.interactions:
        binary = (out / "interactions.bin").read_bytes()
        assert binary[:8] == b"SPYINT01" and (len(binary)-8) % 4110 == 0
        report["interaction_captures"] = (len(binary)-8)//4110
        report["interaction_capture_sha256"] = sha256(binary).hexdigest()
        report["interaction_hook_sha256"] = sha256((ROOT / "tools/reference_interactions.lua").read_bytes()).hexdigest()
        report["capture_script_sha256"] = sha256((out / "capture.lua").read_bytes()).hexdigest()
    if args.world_items:
        binary = (out / "world-items.bin").read_bytes()
        assert binary[:8] == b"SPYWLD01" and (len(binary)-8) % 4110 == 0
        report["world_item_captures"] = (len(binary)-8)//4110
        report["world_item_capture_sha256"] = sha256(binary).hexdigest()
        report["world_item_hook_sha256"] = sha256((ROOT / "tools/reference_world_items.lua").read_bytes()).hexdigest()
        report["capture_script_sha256"] = sha256((out / "capture.lua").read_bytes()).hexdigest()
    if args.setup:
        binary = (out / "setup.bin").read_bytes()
        assert binary[:8] == b"SPYSET01" and (len(binary)-8) % 4111 == 0
        report["setup_captures"] = (len(binary)-8)//4111
        report["setup_capture_sha256"] = sha256(binary).hexdigest()
        report["setup_hook_sha256"] = sha256((ROOT / "tools/reference_setup.lua").read_bytes()).hexdigest()
        report["capture_script_sha256"] = sha256((out / "capture.lua").read_bytes()).hexdigest()
    if args.player_updates:
        binary = (out / "player-updates.bin").read_bytes()
        assert binary[:8] == b"SPYPLY01" and (len(binary)-8) % 4110 == 0
        report["player_update_captures"] = (len(binary)-8)//4110
        report["player_update_capture_sha256"] = sha256(binary).hexdigest()
        report["player_update_hook_sha256"] = sha256((ROOT / "tools/reference_player_updates.lua").read_bytes()).hexdigest()
        report["capture_script_sha256"] = sha256((out / "capture.lua").read_bytes()).hexdigest()
    if args.ai:
        binary = (out / "ai.bin").read_bytes()
        assert binary[:8] == b"SPYAIC01" and (len(binary)-8) % 4113 == 0
        report["ai_captures"] = (len(binary)-8)//4113
        report["ai_capture_sha256"] = sha256(binary).hexdigest()
        report["ai_hook_sha256"] = sha256((ROOT / "tools/reference_ai.lua").read_bytes()).hexdigest()
        report["capture_script_sha256"] = sha256((out / "capture.lua").read_bytes()).hexdigest()
    if args.player_actions:
        binary = (out / "player-actions.bin").read_bytes()
        assert binary[:8] == b"SPYACT01" and (len(binary)-8) % 4111 == 0
        report["player_action_captures"] = (len(binary)-8)//4111
        report["player_action_capture_sha256"] = sha256(binary).hexdigest()
        report["player_action_hook_sha256"] = sha256((ROOT / "tools/reference_player_actions.lua").read_bytes()).hexdigest()
        report["capture_script_sha256"] = sha256((out / "capture.lua").read_bytes()).hexdigest()
    if args.mechanisms:
        binary = (out / "mechanisms.bin").read_bytes()
        assert binary[:8] == b"SPYMEC01" and (len(binary)-8) % 4111 == 0
        report["mechanism_captures"] = (len(binary)-8)//4111
        report["mechanism_capture_sha256"] = sha256(binary).hexdigest()
        report["mechanism_hook_sha256"] = sha256((ROOT / "tools/reference_mechanisms.lua").read_bytes()).hexdigest()
        report["capture_script_sha256"] = sha256((out / "capture.lua").read_bytes()).hexdigest()
    if args.transitions:
        binary = (out / "transitions.bin").read_bytes()
        assert binary[:8] == b"SPYTRN01" and (len(binary)-8) % 4111 == 0
        report["transition_captures"] = (len(binary)-8)//4111
        report["transition_capture_sha256"] = sha256(binary).hexdigest()
        report["transition_hook_sha256"] = sha256((ROOT / "tools/reference_transitions.lua").read_bytes()).hexdigest()
        report["capture_script_sha256"] = sha256((out / "capture.lua").read_bytes()).hexdigest()
    if args.time_expiry:
        binary = (out / "time-expiry.bin").read_bytes()
        assert binary[:8] == b"SPYEXP01" and (len(binary)-8) % 4111 == 0
        report["time_expiry_captures"] = (len(binary)-8)//4111
        report["time_expiry_capture_sha256"] = sha256(binary).hexdigest()
        report["time_expiry_hook_sha256"] = sha256((ROOT / "tools/reference_time_expiry.lua").read_bytes()).hexdigest()
        report["capture_script_sha256"] = sha256((out / "capture.lua").read_bytes()).hexdigest()
    if args.action_engine:
        binary = (out / "action-engine.bin").read_bytes()
        assert binary[:8] == b"SPYENG01" and (len(binary)-8) % 4111 == 0
        report["action_engine_captures"] = (len(binary)-8)//4111
        report["action_engine_capture_sha256"] = sha256(binary).hexdigest()
        report["action_engine_hook_sha256"] = sha256((ROOT / "tools/reference_action_engine.lua").read_bytes()).hexdigest()
        report["capture_script_sha256"] = sha256((out / "capture.lua").read_bytes()).hexdigest()
    if args.respawn:
        binary = (out / "respawn.bin").read_bytes()
        assert binary[:8] == b"SPYRSP01" and (len(binary)-8) % 4111 == 0
        report["respawn_captures"] = (len(binary)-8)//4111
        report["respawn_capture_sha256"] = sha256(binary).hexdigest()
        report["respawn_hook_sha256"] = sha256((ROOT / "tools/reference_respawn.lua").read_bytes()).hexdigest()
        report["capture_script_sha256"] = sha256((out / "capture.lua").read_bytes()).hexdigest()
    if args.combat:
        binary = (out / "combat.bin").read_bytes()
        assert binary[:8] == b"SPYCBT01" and (len(binary)-8) % 4111 == 0
        report["combat_captures"] = (len(binary)-8)//4111
        report["combat_capture_sha256"] = sha256(binary).hexdigest()
        report["combat_hook_sha256"] = sha256((ROOT / "tools/reference_combat.lua").read_bytes()).hexdigest()
        report["capture_script_sha256"] = sha256((out / "capture.lua").read_bytes()).hexdigest()
    if args.item_interactions:
        binary = (out / "item-interactions.bin").read_bytes()
        assert binary[:8] == b"SPYITM01" and (len(binary)-8) % 4111 == 0
        report["item_interaction_captures"] = (len(binary)-8)//4111
        report["item_interaction_capture_sha256"] = sha256(binary).hexdigest()
        report["item_interaction_hook_sha256"] = sha256((ROOT / "tools/reference_item_interactions.lua").read_bytes()).hexdigest()
        report["capture_script_sha256"] = sha256((out / "capture.lua").read_bytes()).hexdigest()
    if args.menu:
        binary = (out / "menu.bin").read_bytes()
        assert binary[:8] == b"SPYMNU01" and (len(binary)-8) % 4111 == 0
        report["menu_captures"] = (len(binary)-8)//4111
        report["menu_capture_sha256"] = sha256(binary).hexdigest()
        report["menu_hook_sha256"] = sha256((ROOT / "tools/reference_menu.lua").read_bytes()).hexdigest()
        report["capture_script_sha256"] = sha256((out / "capture.lua").read_bytes()).hexdigest()
        report["input_plan"][2:2] = ["Right, Down, Select, Left, Up: 12 frames held and 8 released each, on options screen"]
    write_if_changed(out / "report.json", json.dumps(report, indent=2) + "\n")
    print("Captured original NES reference: " + ", ".join(f"{pc}={count}" for pc, count in sorted(counts.items())))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fceux", default="/usr/games/fceux")
    parser.add_argument("--xvfb")
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument("--scheduler", action="store_true", help="Capture NMI video updates and service wait boundaries in a separate directory")
    modes.add_argument("--interactions", action="store_true", help="Capture pure interaction/init/transition calls without an intervening NMI")
    modes.add_argument("--world-items", action="store_true", help="Capture pure placement/item calls without an intervening NMI")
    modes.add_argument("--setup", action="store_true", help="Capture setup/map/HUD calls without an intervening NMI, retaining original X/Y")
    modes.add_argument("--menu", action="store_true", help="Exercise options controls and capture pure menu/audio initialization calls")
    modes.add_argument("--player-updates", action="store_true", help="Capture pure scripted-input and player-overlap calls without an intervening NMI")
    modes.add_argument("--player-actions", action="store_true", help="Capture native action/input-stage comparison calls without an intervening NMI")
    modes.add_argument("--mechanisms", action="store_true", help="Capture pure door/lock/stair calls with source A/Y arguments and NMI filtering")
    modes.add_argument("--transitions", action="store_true", help="Capture pure room effects and room/floor transition calls with NMI filtering")
    modes.add_argument("--item-interactions", action="store_true", help="Capture pure item/trap/object/exit calls with NMI filtering")
    modes.add_argument("--combat", action="store_true", help="Capture pure combat/damage calls with NMI filtering")
    modes.add_argument("--respawn", action="store_true", help="Capture pure clock/death/respawn calls with NMI filtering")
    modes.add_argument("--action-engine", action="store_true", help="Capture pure action calls, excluding NMI and direct-device I/O spans")
    modes.add_argument("--time-expiry", action="store_true", help="Capture pure expiry/9B39 calls, excluding NMI and direct-device I/O spans")
    modes.add_argument("--ai", action="store_true", help="Capture original computer-player calls with source X/A/Y and NMI filtering")
    parser.add_argument("--output", help="Generated capture output directory")
    main(parser.parse_args())
