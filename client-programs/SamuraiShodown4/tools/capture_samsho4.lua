-- Select Slash Haohmaru on both sides, then sample the sprite and palette RAM.
local output = assert(os.getenv("SAMSHO4_CAPTURE_DIR"))
local fields, last = {}, 0
for field in assert(os.getenv("SAMSHO4_CAPTURE_FIELDS")):gmatch("%d+") do
    local number = tonumber(field)
    fields[number] = true
    last = math.max(last, number)
end

local machine = manager.machine
local frontend = os.getenv("SAMSHO4_CAPTURE_FRONTEND")
local screen = machine.screens[":screen"]
local ports = machine.ioport.ports
local memory = machine.devices[":maincpu"].spaces["program"]
local frame = 0

local function press(port, button, active)
    ports[port].fields[button]:set_value(active and 1 or 0)
end

local function vram(index)
    memory:write_u16(0x3c0000, index)
    return memory:read_u16(0x3c0000)
end

emu.register_frame_done(function()
    frame = frame + 1
    if frame > 2632 then return end

    press(":AUDIO_COIN", "Coin 1", frame == 820 or frame == 840)
    press(":edge:joy:START", "1 Player Start", frame == 880)
    press(":edge:joy:START", "2 Players Start", frame == 920)
    press(":edge:joy:JOY1", "P1 A", frame == 1020 or frame == 1120 or frame == 1220 or frame == 1320)
    press(":edge:joy:JOY2", "P2 A", frame == 1040 or frame == 1140 or frame == 1240 or frame == 1340)

    local retreat = frame >= 2154 and frame < 2174
    local crouch = frame >= 2195 and frame < 2215
    local jump = frame >= 2220 and frame < 2230
    local advance = frame >= 2580 and frame < 2632
    press(":edge:joy:JOY1", "P1 Left", retreat)
    press(":edge:joy:JOY2", "P2 Right", retreat)
    press(":edge:joy:JOY1", "P1 Right", advance)
    press(":edge:joy:JOY2", "P2 Left", advance)
    press(":edge:joy:JOY1", "P1 Down", crouch)
    press(":edge:joy:JOY2", "P2 Down", crouch)
    press(":edge:joy:JOY1", "P1 Up", jump)
    press(":edge:joy:JOY2", "P2 Up", jump)
    if frame > 2240 then
        for i, button in ipairs({"A", "B", "C", "D"}) do
            local active = frame == 2240 + i * 70 or (i <= 2 and frame == 2540)
            press(":edge:joy:JOY1", "P1 " .. button, active)
            press(":edge:joy:JOY2", "P2 " .. button, active)
        end
    end

    if frontend and frame == 880 then screen:snapshot(output .. "/title.png") end
    if frontend and frame == 1040 then screen:snapshot(output .. "/select.png") end

    if not fields[frame] then return end
    local file = assert(io.open(string.format("%s/neo-%04d.bin", output, frame), "wb"))
    for i = 0, 4095 do
        file:write(string.pack("<I2", memory:read_u16(0x400000 + i * 2)))
    end
    for i = 0, 381 do
        file:write(string.pack("<I2I2I2", vram(0x8000 + i), vram(0x8200 + i), vram(0x8400 + i)))
        for j = 0, 63 do
            file:write(string.pack("<I2", vram(i * 64 + j)))
        end
    end
    file:close()
    -- These captures have no audio or persistent machine state to flush.
    if frame == last then os.exit(0) end
end)
