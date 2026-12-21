-- Let the MVS start each song normally, then keep the sound CPU playing
-- while the game CPU services the watchdog without issuing further commands.
if samsho4_music_started then return end
samsho4_music_started = true

local output = assert(os.getenv("SAMSHO4_CAPTURE_DIR"))
local scene = assert(os.getenv("SAMSHO4_MUSIC_SCENE"))
local machine = manager.machine
local cpu = machine.devices[":maincpu"]
local memory = cpu.spaces["program"]
local ports = machine.ioport.ports
local last_battle = 0
local routes = {
    title={0x21, 950}, select={0x39, 1000}, haohmaru={0x22, 2100},
    genjuro={0x23, 2155, "Left"}, kazuki={0x51, 2075, "Up"},
    jubei={0x27, 2100, "Down", "Down"}, sogetsu={0x50, 2125, "Left", "Down"},
    amakusa={0x2e, 12500},
    shizumaru={0x25, 2216},
}
local route = assert(routes[scene])
local frame, started, parked = 0, false, false
local park_address = 0x10f000
local function press(port, button, active)
    ports[port].fields[button]:set_value(active and 1 or 0)
end
local tap = memory:install_write_tap(0x320000, 0x320001, "music start", function(_, value, mask)
    if parked and mask & 0xff00 ~= 0 then
        error(string.format("Unexpected sound command after parking: %d %02x", frame, value >> 8))
    end
    local command = value >> 8
    if scene == "amakusa" and mask & 0xff00 ~= 0 and command == 0x29 then last_battle = frame end
    if mask & 0xff00 == 0 or frame < route[2] or started then return end
    if command == route[1] then
        local cue = assert(io.open(output .. "/cue.txt", "w"))
        cue:write(string.format("%d %.9f %02x\n", frame, machine.time:as_double(), command))
        cue:close()
        started = true
    end
end)
emu.register_frame_done(function()
    frame = frame + 1
    if started then
        if parked then
            local pc = cpu.state["PC"].value
            assert(pc == park_address or pc == park_address + 8, string.format("Music capture PC %x", pc))
        else
            -- MOVE.B #0,$300001.L / BRA.S back to MOVE.
            local address = park_address
            for i, opcode in ipairs({0x13fc, 0, 0x0030, 1, 0x60f6}) do
                memory:write_u16(address + (i - 1) * 2, opcode)
            end
            cpu.state["SR"].value = 0x2700
            cpu.state["PC"].value = address
            parked = true
            -- This long capture otherwise crashes when MAME frees the tap on exit.
            if scene == "title" or scene == "amakusa" then tap:remove() end
        end
        return
    end
    if scene == "amakusa" then
        -- Advance Haohmaru through the six opening matches to the boss cue.
        press(":AUDIO_COIN", "Coin 1", frame == 820)
        press(":edge:joy:START", "1 Player Start", frame == 880)
        press(":edge:joy:JOY1", "P1 A", frame == 1020 or (frame >= 1120 and frame < 1560 and frame % 30 < 3))
        if last_battle > 0 and frame == last_battle + 60 then memory:write_u16(0x108642, 0) end
        return
    end
    -- Jubei and Kyoshiro shared command 27 in the combat fixture. The live
    -- stage selection can vary, so request that theme after the driver boots.
    if (scene == "jubei" or scene == "shizumaru") and frame == 2216 then
        memory:write_u16(0x320000, route[1] << 8)
    end
    press(":AUDIO_COIN", "Coin 1", scene ~= "title" and (frame == 820 or frame == 840))
    press(":edge:joy:START", "1 Player Start", frame == 880)
    press(":edge:joy:START", "2 Players Start", frame == 920)
    for _, direction in ipairs({"Left", "Right", "Up", "Down"}) do
        local active = false
        for i = 3, #route do
            active = active or (route[i] == direction and frame == 1053 + 10 * (i - 3))
        end
        press(":edge:joy:JOY1", "P1 " .. direction, active)
        press(":edge:joy:JOY2", "P2 " .. direction, active)
    end
    press(":edge:joy:JOY1", "P1 A", frame == 1020 or frame == 1120 or frame == 1220 or frame == 1320)
    press(":edge:joy:JOY2", "P2 A", frame == (#route > 2 and 1104 or 1040) or frame == 1140 or frame == 1240 or frame == 1340)
end)
