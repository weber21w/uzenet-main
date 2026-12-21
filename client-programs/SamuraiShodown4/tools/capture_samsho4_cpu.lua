-- Capture the first single-player matchup at several initial separations.
-- AI_GAP sets the spacing in arcade world units. AI_PRESSURE adds periodic
-- heavy slashes. CPU actions are produced by the MVS program throughout.
local output = assert(os.getenv("SAMSHO4_CAPTURE_DIR"))
local machine = manager.machine
local cpu = machine.devices[":maincpu"]
local memory = cpu.spaces["program"]
local ports = machine.ioport.ports
local frame = 0
local gap = tonumber(os.getenv("AI_GAP")) or 110
local pressure = os.getenv("AI_PRESSURE") == "1"
-- The single-player actor slots differ from the two-player fixture.
local human, opponent = 0x104a00, 0x104f00
local p1_life, p2_life = 0x108442, 0x108642
local log = assert(io.open(output .. "/combat.bin", "wb"))
local function press(port, button, active)
    ports[port].fields[button]:set_value(active and 1 or 0)
end
emu.register_frame_done(function()
    frame = frame + 1
    press(":AUDIO_COIN", "Coin 1", frame == 820 or frame == 840 or frame == 860 or frame == 900 or frame == 940)
    press(":edge:joy:START", "1 Player Start", frame == 880)
    press(":edge:joy:JOY1", "P1 A", frame >= 1000 and frame < 1600 and frame % 15 < 5)
    if frame >= 1660 and frame % 900 == 760 then
        memory:write_u16(human + 0x2e, 280)
        memory:write_u16(opponent + 0x2e, 280 + gap)
        memory:write_u16(0x108442,252)
        memory:write_u16(0x108642,252)
    end
    if pressure and frame >= 1670 then
        press(":edge:joy:JOY1", "P1 C", frame % 47 < 3)
        press(":edge:joy:JOY1", "P1 A", false)
    end
    if frame >= 800 then
        log:write(string.pack("<I2I2I2I2", 1, frame, memory:read_u16(p1_life), memory:read_u16(p2_life)),
                  memory:read_range(human,human+0xff,8),memory:read_range(opponent,opponent+0xff,8))
    end
    if frame == 4400 then log:close();os.exit(0) end
end)
