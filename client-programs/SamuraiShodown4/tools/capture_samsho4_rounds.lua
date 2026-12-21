-- Capture the round banners and YM2610 voice samples from an MVS single-player bout.
if samsho4_rounds_started then return end
samsho4_rounds_started = true
local machine = manager.machine
local output = assert(os.getenv("SAMSHO4_CAPTURE_DIR"))
local cpu = machine.devices[":maincpu"]
local memory = cpu.spaces["program"]
local ports = machine.ioport.ports
local frame = 0
local banner_fields = {[1881]=true, [1950]=true, [2010]=true, [2340]=true, [3024]=true}

local function press(port, button, active)
    ports[port].fields[button]:set_value(active and 1 or 0)
end

local function vram(index)
    memory:write_u16(0x3c0000, index)
    return memory:read_u16(0x3c0000)
end

local sound = assert(io.open(output .. "/sound.txt", "w"))
local sound_io = machine.devices[":audiocpu"].spaces["io"]
local sound_command, sound_register = 0, 0
local sample_registers = {}
local command_tap = memory:install_write_tap(0x320000, 0x320001, "arcade sound command",
    function(_, value, mask)
        if mask & 0xff00 ~= 0 then
            sound_command = (value >> 8) & 0xff
            sound:write(string.format("command %d %02x %06x\n", frame, sound_command, cpu.state["PC"].value))
        end
    end)
local sample_tap = sound_io:install_write_tap(0x0000, 0xffff, "YM2610 sample registers",
    function(port, value, _)
        port = port & 0xff
        if port == 6 then sound_register = value
        elseif port == 7 then
            sample_registers[sound_register] = value
            if sound_register == 0 and value & 0x80 == 0 then
                for lane = 0, 5 do
                    if value & (1 << lane) ~= 0 then
                        local start = (sample_registers[0x10 + lane] or 0) |
                                      ((sample_registers[0x18 + lane] or 0) << 8)
                        local finish = (sample_registers[0x20 + lane] or 0) |
                                       ((sample_registers[0x28 + lane] or 0) << 8)
                        sound:write(string.format("sample %d %02x %d %04x %04x\n",
                                    frame, sound_command, lane, start, finish))
                    end
                end
            end
        end
    end)
emu.register_frame_done(function()
    frame = frame + 1
    assert(command_tap and sample_tap)
    press(":AUDIO_COIN", "Coin 1", frame == 820)
    press(":edge:joy:START", "1 Player Start", frame == 880)
    press(":edge:joy:JOY1", "P1 A", frame >= 1000 and frame < 1500 and frame % 30 < 3)
    if banner_fields[frame] then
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
    end
    -- Give each fighter a round to expose the second and third battle banners.
    if frame == 1900 then memory:write_u16(0x108642, 0) end
    if frame == 2460 then memory:write_u16(0x108442, 0) end
    if frame == 3150 then sound:close(); os.exit(0) end
end)
