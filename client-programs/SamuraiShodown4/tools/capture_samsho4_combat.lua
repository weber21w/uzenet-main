-- Capture Slash mirror matches, or a rising-slash attacker versus each defender.
-- Position and health seeds isolate each attack. The arcade handles the input,
-- animation scripts, collision, guard, damage and victim reaction.
if samsho4_combat_started then return end
samsho4_combat_started = true

local output = assert(os.getenv("SAMSHO4_CAPTURE_DIR"))
local machine = manager.machine
local cpu = machine.devices[":maincpu"]
local memory = cpu.spaces["program"]
local ports = machine.ioport.ports
local p1, p2 = 0x103c00, 0x104000
local p1_life, p2_life = 0x108442, 0x108642
local frame = 0
local fighter = os.getenv("SAMSHO4_FIGHTER") or "haohmaru"
local defender_id=tonumber(os.getenv("SAMSHO4_DEFENDER_ID"))
local defender_plan={}
for value in (os.getenv("SAMSHO4_DEFENDER_PLAN") or ""):gmatch("%d+") do defender_plan[#defender_plan+1]=tonumber(value) end
local unarmed_plan={}
for value in (os.getenv("SAMSHO4_UNARMED_CASE_PLAN") or ""):gmatch("%d+") do unarmed_plan[#unarmed_plan+1]=tonumber(value) end
local finish_capture = os.getenv("SAMSHO4_FINISH_CAPTURE") == "1"
local finish_no_contest = os.getenv("SAMSHO4_NO_CONTEST") == "1"
local finish_far = os.getenv("SAMSHO4_FINISH_FAR") == "1"
local finish_air = os.getenv("SAMSHO4_FINISH_AIR") == "1"
local knockdown_capture = os.getenv("SAMSHO4_KNOCKDOWN") == "1"
local knockdown_attacker = os.getenv("SAMSHO4_KNOCKDOWN_ATTACKER") or "haohmaru"
local selection = {
    nakoruru={[1053]="Right",[1063]="Right"},
    zankuro={},
    galford={[1053]="Down"},
    hanzo={[1053]="Left",[1063]="Down",[1073]="Down"},
    amakusa={[1053]="Up",[1063]="Left"},
    gaira={[1053]="Left",[1063]="Left",[1073]="Down"},
    genjuro={[1053]="Left"},
    kazuki={[1053]="Up"},
    jubei={[1053]="Down",[1063]="Down"},
    sogetsu={[1053]="Up",[1063]="Left",[1073]="Left"},
    ukyo={[1053]="Left",[1063]="Down"},
    rimururu={[1053]="Right"},
    shizumaru={[1053]="Right",[1063]="Down"},
    charlotte={[1053]="Right",[1063]="Up"},
    kyoshiro={[1053]="Left",[1063]="Left",[1073]="Down",[1083]="Down"},
}
local compact_fighter = fighter == "rimururu" or fighter == "shizumaru" or fighter == "charlotte" or fighter == "nakoruru"
if fighter == "rimururu" or fighter == "nakoruru" then p2 = 0x104100 end
if fighter == "galford" then p2 = 0x104200 end
local directions = selection[fighter]
-- Zankuro is absent from the versus grid. Override the actor identity only
-- during initialization so the arcade still executes his Slash scripts.
local boss_taps = {}
if fighter == "zankuro" and finish_capture then
    boss_taps[1] = memory:install_write_tap(0x100800,0x107fff,"final boss identity",function(address,_,mask)
        if address & 0xff == 0x1e and cpu.state.PC.value == 0x43f8c and mask == 0xffff then return 13 end
    end)
elseif fighter == "zankuro" then
    for _, actor in ipairs(knockdown_capture and {p2} or {p1, p2}) do
        local addr = actor + 0x1e
        boss_taps[#boss_taps + 1] = memory:install_write_tap(addr, addr + 1, "boss mirror", function(_, _, mask)
            if cpu.state.PC.value == 0x43f8c and mask == 0xffff then return actor==p2 and defender_id or 13 end
        end)
    end
end
local defender_tap=defender_id and fighter~="zankuro" and memory:install_write_tap(p2+0x1e,p2+0x1f,"mixed defender",function(_,_,mask)
    if cpu.state.PC.value==0x43f8c and mask==0xffff then return defender_id end
end)
if knockdown_capture and knockdown_attacker=="zankuro" then
    local addr=p1+0x1e
    boss_taps[#boss_taps+1]=memory:install_write_tap(addr,addr+1,"boss attacker",function(_,_,mask)
        if cpu.state.PC.value==0x43f8c and mask==0xffff then return 13 end
    end)
end
local special_plan = os.getenv("SAMSHO4_SPECIAL_PLAN")
local special_step = tonumber(os.getenv("SAMSHO4_SPECIAL_STEP")) or 2
local special_delay = tonumber(os.getenv("SAMSHO4_SPECIAL_DELAY")) or 0
local rapid_period = tonumber(os.getenv("SAMSHO4_RAPID_PERIOD")) or 4
local rapid_fields = tonumber(os.getenv("SAMSHO4_RAPID_FIELDS")) or 44
local rapid_neutral = os.getenv("SAMSHO4_RAPID_NEUTRAL") == "1"
local charge_fields = tonumber(os.getenv("SAMSHO4_CHARGE_FIELDS")) or 90
local special_invulnerable = os.getenv("SAMSHO4_SPECIAL_INVULNERABLE") == "1"
local dash_attacks = os.getenv("SAMSHO4_DASH_ATTACKS") == "1"
local case_fields = tonumber(os.getenv("SAMSHO4_CASE_FIELDS")) or (dash_attacks and 220 or special_plan and 400 or (directions and 200 or 140))
do local f=assert(io.open(output.."/capture-fields.txt","w"));f:write(case_fields);f:close() end
local added = directions and fighter ~= "genjuro"
local movement = os.getenv("SAMSHO4_MOVEMENT") == "1"
local visual_capture = os.getenv("SAMSHO4_VISUAL_CAPTURE") == "1"
local victory_capture = os.getenv("SAMSHO4_VICTORY") == "1"
local cases = {}
for _, posture in ipairs({"near", "far", "low", "air"}) do
    for _, button in ipairs({"A", "B", "C", "D"}) do
        cases[#cases + 1] = {posture, button, false, true}
    end
end
for _, posture in ipairs({"near", "far", "low", "air"}) do
    for _, button in ipairs({"A", "B", "C", "D"}) do
        cases[#cases + 1] = {posture, button, false}
    end
end
for _, posture in ipairs({"near", "far", "low"}) do
    for _, button in ipairs({"A", "B", "C", "D"}) do
        cases[#cases + 1] = {posture, button, true}
    end
end
cases[#cases + 1] = {"jump", "", false}
cases[#cases + 1] = {"fall", "C", false}
cases[#cases + 1] = {"forward", "", false}
cases[#cases + 1] = {"backward", "", false}
cases[#cases + 1] = {"crouch", "", false}
for _, modifier in ipairs({"rage", "low_health", "counter", "rage_counter"}) do
    for _, button in ipairs({"A", "B", "C", "D"}) do
        cases[#cases + 1] = {"near", button, false, false, modifier}
    end
end
cases[#cases + 1] = {"ko", "C", false}
if movement then
    cases = {{"jump_forward"}, {"jump_back"}, {"run"}, {"backhop"}, {"dodge"}, {"behind"}}
    if not directions then
        cases[#cases + 1] = {"uppercut"}
        cases[#cases + 1] = {"uppercut_hit"}
    end
end

if dash_attacks then
    -- Let the opening match settle before recording the four button cases.
    cases = {{"near","A"},{"near","A"},{"near","B"},{"near","C"},{"near","D"}}
end
if visual_capture then while #cases > 16 do table.remove(cases) end end
if victory_capture or finish_capture then cases = {{"ko", "C", false}} end

local effects = os.getenv("SAMSHO4_CAPTURE_EFFECTS") == "1"
if effects then
    cases = {{"near", "C"}, {"near", "C", true}}
end

if special_plan then
    cases = {}
    for motion, buttons, distance, setup in special_plan:gmatch("(%d+):([ABCD]+):(%w+):(%w+)") do
        cases[#cases + 1] = {"special", buttons, setup == "guard" or setup == "standguard", false, nil, motion, distance, setup}
    end
    assert(#cases > 0)
end
if os.getenv("SAMSHO4_DEFENSE_ONLY")=="1" then
    assert(not special_plan)
    local all=cases;cases={}
    local mapping=assert(io.open(output.."/case-map.txt","w"))
    for n=17,44 do cases[#cases+1]=all[n];mapping:write(#cases.." "..n.."\n") end
    for _,n in ipairs({46,66}) do cases[#cases+1]=all[n];mapping:write(#cases.." "..n.."\n") end
    mapping:close()
end

local function press(port, button, active)
    ports[port].fields[button]:set_value(active and 1 or 0)
end

local function vram(index)
    memory:write_u16(0x3c0000, index)
    return memory:read_u16(0x3c0000)
end

local function sprite_dump(path)
    local file = assert(io.open(path, "wb"))
    for i = 0, 4095 do
        file:write(string.pack("<I2", memory:read_u16(0x400000 + i * 2)))
    end
    for i = 0, 381 do
        file:write(string.pack("<I2I2I2", vram(0x8000 + i), vram(0x8200 + i), vram(0x8400 + i)))
        for j = 0, 63 do file:write(string.pack("<I2", vram(i * 64 + j))) end
    end
    file:close()
end

local tornado_capture = os.getenv("SAMSHO4_TORNADO") == "1"
local tornado_trace = tornado_capture and assert(io.open(output .. "/tornado.bin", "wb"))
local tornado_seen = {}
local seen = {}
local timelines={}
for timeline in (os.getenv("SAMSHO4_TIMELINES") or ""):gmatch("[^|]+") do
    local events={}
    for lo,hi,a,b in timeline:gmatch("(%d+)%-(%d+):(%d+):(%d+)") do
        events[#events+1]={tonumber(lo),tonumber(hi),tonumber(a),tonumber(b)}
    end
    timelines[#timelines+1]=events
end
local combo_routes={}
for route in (os.getenv("SAMSHO4_COMBO_ROUTES") or ""):gmatch("[^|]+") do
    local row={};for mask in route:gmatch("%d+") do row[#row+1]=tonumber(mask) end
    combo_routes[#combo_routes+1]=row
end
local child_trace=os.getenv("SAMSHO4_CHILD_TRACE")=="1" and assert(io.open(output.."/children.bin","wb"))
local child_base={}
local control_trace=#timelines>0 and assert(io.open(output.."/system-control.bin","wb"))
local previous
local previous_weapons={}
local fixture_selectors={}
samsho4_fixture_selectors=fixture_selectors
if os.getenv("SAMSHO4_WEAPON_ACTION_FIXTURE")=="1" then
    for side,base in ipairs({0x108412,0x108612}) do
        fixture_selectors[#fixture_selectors+1]=memory:install_write_tap(base+0x5a,base+0x5b,"weapon resource orientation",function(address,value,mask)
            local elapsed=frame-2500
            if os.getenv("SAMSHO4_WEAPON_FIXTURE_DEBUG")=="1" and elapsed%case_fields>=32 and elapsed%case_fields<=34 then
                local f=assert(io.open(output.."/fixture-tap.txt","a"));f:write(string.format("%d %x %x %x %x\n",elapsed,address,value,mask,cpu.state.PC.value));f:close()
            end
            local fixture=tonumber(os.getenv("SAMSHO4_WEAPON_FIXTURE_INDEX")) or elapsed//case_fields+1
            local selector=fixture==5 and (side==1 and 0 or 4) or nil
            if selector and elapsed%case_fields>=32 and elapsed%case_fields<=33 and mask&0xff~=0 then
                return (value&0xff00)|selector
            end
        end)
    end
    fixture_selectors[#fixture_selectors+1]=memory:install_write_tap(p2+0xe,p2+0xf,"weapon resource facing",function(_,value,mask)
        local elapsed=frame-2500
        local fixture=tonumber(os.getenv("SAMSHO4_WEAPON_FIXTURE_INDEX")) or elapsed//case_fields+1
        if (fixture==2 or fixture==3 or fixture==8) and elapsed%case_fields>=32 and elapsed%case_fields<=33 then return value|2 end
    end)
end
local recovery_start={}
local recovery_control=os.getenv("SAMSHO4_RECOVERY_CONTROL")=="1" and assert(io.open(output.."/recovery-control.bin","wb"))
local healing_visuals=os.getenv("SAMSHO4_HEAL_VISUALS")=="1" and assert(io.open(output.."/healing.bin","wb"))
local no_contest_start
local log = assert(io.open(output .. "/combat.bin", "wb"))
local tag_log = os.getenv("SAMSHO4_ACTOR_TAGS") == "1" and assert(io.open(output .. "/actor-tags.txt", "w"))
local tag_seen = {}
local damage = assert(io.open(output .. "/damage.txt", "w"))
local visuals = visual_capture and assert(io.open(output .. "/visual.bin", "wb"))
local stages = {[0x44f0e] = true, [0x45046] = true, [0x450f4] = true,
                [0x45238] = true, [0x4530a] = true}
local recovery_trace=os.getenv("SAMSHO4_RECOVERY_TRACE")=="1"
local range_log=os.getenv("SAMSHO4_GUARD_RANGE")=="1" and assert(io.open(output.."/guard-range.txt","w"))
local range_tap=range_log and memory:install_write_tap(0x2ffff0,0x2ffff1,"guard range",function(_,_,_)
    if frame>=2500 and cpu.state.PC.value==0x445ea then
        local elapsed=frame-2500
        range_log:write(string.format('%d %d %x %x %x\n',elapsed//case_fields+1,elapsed%case_fields,memory:read_u16(p1+0x1e),memory:read_u16(p2+0x1e),cpu.state.D1.value&0xffff))
    end
end)
local caller_log=recovery_trace and assert(io.open(output.."/callers.txt","w"))
local recovery_motion=os.getenv("SAMSHO4_RECOVERY_MOTION")=="1"
local guard_motion=os.getenv("SAMSHO4_GUARD_MOTION")=="1"
local reaction_motion=os.getenv("SAMSHO4_REACTION_MOTION")=="1"
local motion_log=(recovery_motion or guard_motion or reaction_motion) and assert(io.open(output.."/motion.txt","w"))
local motion_tap=(recovery_motion or guard_motion or reaction_motion) and memory:install_write_tap(p2+0x2e,p2+0x2f,"actor motion",function(_,value,mask)
    if frame>=2500 then
        local state=memory:read_u16(p2+0x22)
        if reaction_motion or state==0x61 or (recovery_motion and state>=0x65 and state<=0x74) or (guard_motion and (state>=0xe4 and state<=0xeb)) then
            local elapsed=frame-2500
            motion_log:write(string.format('%d %d %x %x %d %d %x %x %x\n',elapsed//case_fields+1,elapsed%case_fields,state,cpu.state.PC.value,memory:read_u16(p2+0x2e),value,mask,cpu.state.D1.value,cpu.state.D3.value))
        end
    end
end)
local state_log = (finish_capture or recovery_trace) and assert(io.open(output .. "/states.txt", "w"))
local state_tap = (finish_capture or recovery_trace) and memory:install_write_tap(0x100800,0x107fff,"finish states",function(address,value,mask)
    if frame>(recovery_trace and 2500 or 3200) and address==p2+0x22 then
        state_log:write(string.format("%d %x %x\n",frame-2500,cpu.state.PC.value,value))
        if caller_log then
            local sp=cpu.state.A7.value
            caller_log:write(string.format('%d %x %x %x %x %x\n',frame-2500,value,memory:read_u32(sp),memory:read_u32(sp+4),memory:read_u32(sp+8),cpu.state.A2.value))
        end
    end
end)
-- Which routine requests each player-one action, with its return addresses.
local request_log=os.getenv("SAMSHO4_ACTION_TRACE")=="1" and assert(io.open(output.."/requests.txt","w"))
local request_tap=request_log and memory:install_write_tap(0x100800,0x107fff,"action requests",function(address,value,mask)
    local elapsed=frame-2500
    if elapsed>=0 and ((address==p1+0x22 and value~=memory:read_u16(p1+0x22)) or address==p1+0x20) then
        local sp=cpu.state.A7.value
        request_log:write(string.format("%d %d %s%x %x",elapsed//case_fields+1,elapsed%case_fields,address==p1+0x20 and "cmd " or "",value,cpu.state.PC.value))
        for n=0,5 do request_log:write(string.format(" %x",memory:read_u32(sp+n*4))) end
        request_log:write("\n");request_log:flush()
    end
end)
local damage_tap = memory:install_write_tap(0x10941a, 0x10941b, "normal damage",
    function(_, value, _)
        local pc = cpu.state["PC"].value
        if frame >= 2500 and stages[pc] then
            local victim = cpu.state["A2"].value
            damage:write(string.format("%d %x %x %x %x\n", (frame - 2500) // case_fields + 1,
                         pc, value, cpu.state["D1"].value & 0xffff, victim))
        end
    end)
-- Keep the Z80 sound commands and YM2610 sample ranges aligned to the input fixtures.
local sound = assert(io.open(output .. "/sound.txt", "w"))
local sound_owners=os.getenv("SAMSHO4_SOUND_OWNERS")=="1" and assert(io.open(output.."/sound-owners.txt","w"))
local owner_tap=sound_owners and memory:install_write_tap(0x108ef0,0x108fef,"sound actor",function(address,value,mask)
    if frame>=2500 and cpu.state.PC.value==0x55d0 then
        sound_owners:write(string.format('%d %x %x %x %x\n',frame,cpu.state.A4.value,address,value,mask))
    end
end)
local sound_only = os.getenv("SAMSHO4_SOUND_ONLY")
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
    if sound_owners then assert(owner_tap) end
    if state_log then assert(state_tap) end
    if motion_log then assert(motion_tap) end
    if request_log then assert(request_tap) end
    if range_log then assert(range_tap) end
    if defender_tap then assert(defender_id) end
    if fighter == "zankuro" then assert(#boss_taps == ((knockdown_capture or finish_capture) and 1 or 2)+(knockdown_capture and knockdown_attacker=="zankuro" and 1 or 0)) end
    if frame < 2500 then
        press(":AUDIO_COIN", "Coin 1", frame == 820 or frame == 840)
        press(":edge:joy:START", "1 Player Start", frame == 880)
        press(":edge:joy:START", "2 Players Start", frame == 920)
        press(":edge:joy:JOY1", "P1 A", frame == 1020 or frame == 1120 or frame == 1220 or frame == 1320)
        press(":edge:joy:JOY2", "P2 A", frame == (directions and fighter ~= "zankuro" and 1104 or 1040) or frame == 1140 or frame == 1240 or frame == 1340)
        if directions or knockdown_capture then
            for _, direction in ipairs({"Left", "Right", "Up", "Down"}) do
                local active = (directions or {})[frame] == direction
                press(":edge:joy:JOY1", "P1 " .. direction, knockdown_capture and (selection[knockdown_attacker] or {})[frame] == direction or
                      (not knockdown_capture and active))
                press(":edge:joy:JOY2", "P2 " .. direction, active)
            end
        end
        return
    end
    assert(damage_tap)
    if finish_capture then
        local first, second = memory:read_u32(0x108330), memory:read_u32(0x108334)
        if first >= 0x100800 and first < 0x108000 then p1 = first end
        if second >= 0x100800 and second < 0x108000 then p2 = second end
    end
    if frame == 2500 then
        local random = assert(io.open(output .. "/bios-random.bin", "wb"))
        random:write(memory:read_range(0xc04200, 0xc042ff, 8))
        random:close()
    end
    local elapsed = frame - 2500
    local index = math.min(#cases, elapsed // case_fields + 1)
    local tick = elapsed - (index - 1) * case_fields
    local case = cases[index]
    -- Optional inventory: every named helper actor alive during each case.
    if tag_log and tick >= 0 then
        for address = 0x100800, 0x107e00, 0x100 do
            local tag = memory:read_u32(address + 0x10)
            if tag ~= 0 and memory:read_u32(address) ~= 0 then
                local key = index * 4294967296 + tag
                if not tag_seen[key] then
                    tag_seen[key] = true
                    tag_log:write(string.format("%d %d %x %08x%08x %x\n", index, tick, address, tag, memory:read_u32(address + 0x14), memory:read_u16(address + 0x22)))
                end
            end
        end
    end
    if tick == math.max(case_fields+30,(finish_capture and 2400 or victory_capture and 1200 or ((compact_fighter or fighter == "gaira" or fighter == "amakusa") and 610 or 430))) then
        if state_log then state_log:close() end
        if tag_log then tag_log:close() end
        if caller_log then caller_log:close() end
        if motion_log then motion_log:close() end
        if recovery_control then recovery_control:close() end
        if control_trace then control_trace:close() end
        if healing_visuals then healing_visuals:close() end
        if child_trace then child_trace:close() end
        if range_log then range_log:close() end
        if visuals then visuals:close() end
        log:close()
        damage:close()
        sound:close()
        if sound_owners then sound_owners:close() end
        if tornado_trace then tornado_trace:close() end
        os.exit(0)
    end
    if os.getenv("SAMSHO4_SYSTEM_RAM")=="1" and (tick==31 or tick==41 or tick==60 or tick==100 or tick==160 or tick==240 or tick==320) then
        local f=assert(io.open(string.format("%s/ram-%d-%03d.bin",output,index,tick),"wb"))
        f:write(memory:read_range(0x100000,0x10ffff,8));f:close()
        sprite_dump(string.format("%s/ram-%d-%03d.sprite",output,index,tick))
    end
    if finish_capture and tick % 120 == 0 then
        local ram = assert(io.open(string.format("%s/ram-%04d.bin", output, tick), "wb"))
        ram:write(memory:read_range(0x100000, 0x10ffff, 8));ram:close()
    end
    local posture, button, guard, whiff, modifier, motion, distance, setup = table.unpack(case, 1, 8)
    local counter = modifier == "counter" or modifier == "rage_counter"
    local enraged = modifier == "rage" or modifier == "rage_counter"
    local far, air = posture == "far", posture == "air"
    local low, fall, ko = posture == "low", posture == "fall", posture == "ko"
    if tick == (compact_fighter and not movement and 14 or 20) then
        if tornado_capture then
            for address = 0x100800, 0x107e00, 0x100 do
                if memory:read_u32(address + 0x10) == 0x53454e50 then
                    memory:write_u16(address + 0x1c, 0)
                end
            end
        end
        memory:write_u16(0x108368, 0x5900)
        memory:write_u16(p1 + 0x2e, posture == "forward" and 245 or 285)
        local target_x, target_hp = 318, 252
        if far then
            target_x = (fighter == "gaira" or fighter == "amakusa") and 465 or
                       (fighter == "jubei" or fighter == "sogetsu" or fighter == "ukyo" or fighter == "kyoshiro") and 440 or 390
        elseif posture == "forward" or posture == "backward" then
            target_x = 390
        elseif air then
            target_x = 311
        end
        if movement then
            target_x = (posture == "behind" or posture == "uppercut_hit") and 318 or 465
            memory:write_u16(p1 + 0x2e, 285)
        end
        if special_plan then
            if defender_plan[index] then memory:write_u16(p2+0x1e,defender_plan[index]) end
            target_x = distance == "far" and 440 or (tornado_capture and 380 or (setup == "close" and 305 or 320))
            if os.getenv("SAMSHO4_CAPTURE_ORIGIN") then
                local origin=tonumber(os.getenv("SAMSHO4_CAPTURE_ORIGIN"))
                memory:write_u16(p1+0x2e,origin)
                target_x=origin+(distance=="far" and 155 or setup=="close" and 20 or 35)
            end
            local gap=tonumber(distance:match("^gap(%d+)$"))
            if gap then target_x=memory:read_u16(p1+0x2e)+gap end
        end
        if ko then
            target_hp = 1
        elseif modifier == "low_health" then
            target_hp = added and 80 or 48
        end
        memory:write_u16(p2 + 0x2e, dash_attacks and 465 or target_x)
        memory:write_u16(p1_life, 252)
        memory:write_u16(p2_life, target_hp)
        memory:write_u16(0x10844c, (enraged or setup == "rage") and 0x4000 or 0)
        memory:write_u32(0x10841e, 0)
        memory:write_u16(0x10864c, 0)
        memory:write_u32(0x10861e, 0)
        memory:write_u16(0x10847c, 0)
        memory:write_u16(0x10867c, 0)
    end
    -- Rage Explosion is spent once per match (a2+$146, a2+$147 and the
    -- gauges at $13e/$142): every case starts with it unused.
    if os.getenv("SAMSHO4_RAGE_RESET")=="1" and tick==21 then
        local lives={};for v in (os.getenv("SAMSHO4_P1_LIVES") or ""):gmatch("%d+") do lives[#lives+1]=tonumber(v) end
        if lives[index] then memory:write_u16(p1_life,lives[index]) end
        for _,base in ipairs({0x108412,0x108612}) do
            memory:write_u32(base+0x13e,0);memory:write_u32(base+0x142,0)
            memory:write_u16(base+0x146,0)
        end
    end
    if os.getenv("SAMSHO4_WEAPON_RESET")=="1" and tick==21 then
        for _,base in ipairs({0x108412,0x108612}) do
            memory:write_u8(base+0xb,memory:read_u8(base+0xb)&0xfe)
            memory:write_u8(base+0xa,memory:read_u8(base+0xa)&0xf6)
            memory:write_u8(base+0x9b,0);memory:write_u8(base+0x13c,0)
        end
        for address=0x100800,0x107e00,0x100 do
            local tag=memory:read_u32(address+0x10)
            if tag==0x4554432d and (memory:read_u16(address+0x14)==0x3032 or memory:read_u16(address+0x14)==0x3033) then memory:write_u16(address+0x1c,0) end
        end
    end
    if tick==21 then
        local bare=os.getenv("SAMSHO4_UNARMED")
        if unarmed_plan[index] then
            memory:write_u8(0x10841d,(memory:read_u8(0x10841d)&0xfe)|(unarmed_plan[index]&1))
            memory:write_u8(0x10861d,(memory:read_u8(0x10861d)&0xfe)|((unarmed_plan[index]>>1)&1))
        end
        if bare=="1" or bare=="both" or bare=="first" then memory:write_u8(0x10841d,memory:read_u8(0x10841d)|1) end
        if bare=="1" or bare=="both" or bare=="second" then memory:write_u8(0x10861d,memory:read_u8(0x10861d)|1) end
    end
    if os.getenv("SAMSHO4_BARE_DASH_FIXTURE")=="1" then
        if index>=2 and index<=5 and tick>=32 and tick<=160 then memory:write_u8(p2+0xe,memory:read_u8(p2+0xe)|0x40) end
        if index>=6 and tick>=44 and tick<=75 and memory:read_u16(p2_life)==252 then memory:write_u16(p2+0x2e,memory:read_u16(p1+0x2e)+20) end
    end
    if os.getenv("SAMSHO4_WEAPON_ACTION_FIXTURE")=="1" and tick==32 then
        -- Resource-only fixture. These request/entry pairs are observed in
        -- real-input captures. Execute the original common actor routines;
        -- do not use these forced entries as evidence of input acceptance.
        local function enter(actor,controller,request,pc,selector,bare)
            memory:write_u8(controller+0xb,(memory:read_u8(controller+0xb)&0xfe)|(bare and 1 or 0))
            memory:write_u8(controller+0x5b,selector)
            memory:write_u16(actor+0x20,os.getenv("SAMSHO4_RESOURCE_DIRECT")=="1" and 0xffff or request)
            memory:write_u32(actor,pc)
        end
        local fixture=tonumber(os.getenv("SAMSHO4_WEAPON_FIXTURE_INDEX")) or index
        if fixture==1 then enter(p1,0x108412,0x36,0x4b3d4,0,false)
        elseif fixture==2 then enter(p2,0x108612,0x359,0x4fd5a,5,false)
        elseif fixture==3 then enter(p2,0x108612,0x35a,0x4fdb4,5,false)
        elseif fixture==4 then enter(p1,0x108412,0x36,0x4b3d4,0,true)
        elseif fixture==5 then
            enter(p1,0x108412,0x13a,0x4bc32,0,true)
            enter(p2,0x108612,0x355,0x4fc04,4,false)
        elseif fixture==6 then enter(p1,0x108412,0x35,0x4abbe,0,false)
        elseif fixture==7 then enter(p1,0x108412,0x39,0x4b4fc,0,true)
        elseif fixture==8 then enter(p2,0x108612,0x358,0x4fd00,5,false)
        end
    end
    if os.getenv("SAMSHO4_BARE_RECOVERY_FIXTURE")=="1" and index<=10 and tick==32 then
        -- Seed the same prone entry already used by the pursuit fixture.
        -- Recovery and healing still require real controller inputs.
        local alternate=index>5
        memory:write_u8(0x108618,0);memory:write_u8(0x108619,4)
        memory:write_u8(0x10861c,0);memory:write_u8(0x10861d,alternate and 0x43 or 0x03)
        memory:write_u32(0x10865e,0x3c00);memory:write_u16(0x108648,0)
        memory:write_u8(p2+0xf6,0);memory:write_u16(p2+0x88,0);memory:write_u16(p2_life,200)
        memory:write_u16(p2+0x20,0x349);memory:write_u32(p2,0x4f7b8)
        memory:write_u32(p2+0x32,0);memory:write_u32(p2+0x3e,0);memory:write_u32(p2+0x42,0)
    end
    if setup and setup:sub(1,7)=="pursuit" and tick==21 then
        -- Seed a prone, armed opponent; the ROM handles command recognition,
        -- target checks, attack scripts and damage without forced attacker actions.
        memory:write_u16(p2+0x20,0x349);memory:write_u16(p2+0xfe,0xffff)
        memory:write_u32(p2,0x4f7b8);memory:write_u32(p2+0x36,0)
        memory:write_u8(0x108618,0);memory:write_u8(0x108619,4)
        local bare=memory:read_u8(0x10861d)&1
        memory:write_u8(0x10861c,0);memory:write_u8(0x10861d,(setup:find("alternate") and 0x42 or 0x02)|bare)
        memory:write_u32(0x10865e,0x3c00);memory:write_u16(0x108648,0)
        memory:write_u8(p2+0xf6,0);memory:write_u16(p2+0x88,0)
    end
    if setup and setup:sub(1,7)=="pursuit" then
        if tick==31 then
            if setup:find("ko") then memory:write_u16(p2_life,1) end
            memory:write_u32(p1+0x2e,250*65536)
            memory:write_u32(p2+0x2e,(250+(tonumber(distance:match("gap(%d+)")) or 48))*65536)
        end
        if setup:find("whiff") and tick==35 then memory:write_u32(p2+0x2e,500*65536) end
    end
    local fire = dash_attacks and 75 or air and 41 or 30
    if fighter == "zankuro" and air and button == "C" and not whiff and tick == 53 then
        memory:write_u16(p2+0x32, 0)
    end
    if fighter == "zankuro" and air and button == "C" and not whiff and tick >= 48 and tick < 64 then
        memory:write_u16(p2+0x2e, memory:read_u16(p1+0x2e)+48)
    end
    local ninja_kick = not special_plan and (fighter == "hanzo" or fighter == "galford") and button == "D" and not whiff
    local ninja_high_kick = ninja_kick and not guard and not air and not low
    if ninja_kick and not air and tick >= fire + 2 and tick <= fire + 13 then
        memory:write_u16(p2 + 0x2e, memory:read_u16(p1 + 0x2e) + 20)
    end
    if ninja_high_kick and tick >= 33 and tick < 46 then
        memory:write_u16(p2 + 0x2e, memory:read_u16(p1 + 0x2e) + 52)
    elseif ninja_kick and air and tick >= 43 and tick < 61 then
        memory:write_u16(p2 + 0x2e, memory:read_u16(p1 + 0x2e) + (fighter == "galford" and 56 or 43))
    end
    press(":edge:joy:JOY1", "P1 Down", (low or posture == "crouch") and tick >= 23 and tick < 85)
    press(":edge:joy:JOY1", "P1 Right", posture == "forward" and tick >= 30 and tick < 62)
    if dash_attacks then
        local running = memory:read_u16(p1 + 0x22) == 0x35
        press(":edge:joy:JOY1", "P1 Right", tick < fire + 5 and
              ((running and tick >= 35) or tick == 30 or tick == 35 or
               tick == 46 or tick == 51 or tick == 62 or tick >= 67))
        if tick >= 30 and tick < fire then
            memory:write_u16(p1 + 0x2e, 285)
            memory:write_u16(p2 + 0x2e, 465)
        end
    end
    press(":edge:joy:JOY1", "P1 Left", posture == "backward" and tick >= 30 and tick < 62)
    press(":edge:joy:JOY1", "P1 Up", (air or posture == "jump") and tick >= 26 and tick < 30)
    if compact_fighter and air and not whiff and tick >= 40 and tick < 66 then
        local gap = fighter == "charlotte" and button == "D" and 16 or fighter == "nakoruru" and button == "A" and 55 or 8
        memory:write_u16(p2 + 0x2e, memory:read_u16(p1 + 0x2e) + gap)
    end
    local fall_jump = (fighter == "hanzo" or fighter == "galford") and 52 or fighter == "charlotte" and 20 or fighter == "shizumaru" and 44 or 45
    local defender_jump = fighter == "galford" and button == "D" and 34 or compact_fighter and 20 or (fighter == "sogetsu" or fighter == "ukyo") and button == "B" and 34 or 28
    press(":edge:joy:JOY2", "P2 Up", (ninja_high_kick and tick >= 31 and tick < 34) or
          (fall and tick >= fall_jump and tick < fall_jump + 4) or
          (air and not whiff and tick >= defender_jump and tick < defender_jump + 4))
    local guard_end=os.getenv("SAMSHO4_SYSTEM_GUARD_HOLD")=="1" and 250 or (directions and 90 or 76)
    press(":edge:joy:JOY2", "P2 Right", guard and tick >= fire and tick < guard_end)
    press(":edge:joy:JOY2", "P2 Down", guard and setup ~= "standguard" and os.getenv("SAMSHO4_STAND_GUARD")~="1" and (special_plan or not directions or low or button ~= "D" or os.getenv("SAMSHO4_CROUCH_GUARD")=="1") and tick >= fire and tick < guard_end)
    local counter_start = (button == "C" or button == "D") and 34 or 28
    press(":edge:joy:JOY2", "P2 C", counter and tick >= counter_start and tick < 39)
    for _, key in ipairs({"A", "B", "C", "D"}) do
        press(":edge:joy:JOY1", "P1 " .. key, key == button and tick >= fire and tick < fire + 5)
    end
    -- Move the target into contact range after the far variant is selected.
    if fighter == "amakusa" and far and not whiff and not guard and
        (button == "A" or button == "C") and tick >= fire + 2 and tick <= 70 then
        memory:write_u16(p2 + 0x2e, button == "A" and 375 or 455)
    elseif tick == fire + 2 then
        if whiff then memory:write_u16(p2 + 0x2e, visual_capture and 318 or 465)
        elseif far then memory:write_u16(p2 + 0x2e, 329) end
    end
    if whiff and tick >= fire + 2 and tick < 120 then
        memory:write_u8(p2 + 0x0e, memory:read_u8(p2 + 0x0e) | 0x40)
    elseif tick == 120 then
        memory:write_u8(p2 + 0x0e, memory:read_u8(p2 + 0x0e) & 0xbf)
    end
    if movement then
        local jump = posture == "jump_forward" or posture == "jump_back"
        local run = posture == "run" or posture == "backhop"
        local dash = run and ((tick >= 30 and tick < 32) or (tick >= 35 and tick < 62))
        local leap = jump and tick >= 30 and tick < 34
        local evade = (posture == "dodge" or posture == "behind") and tick == 30
        local uppercut = posture == "uppercut" or posture == "uppercut_hit"
        press(":edge:joy:JOY1", "P1 Up", leap)
        press(":edge:joy:JOY1", "P1 Right", (posture == "jump_forward" and leap) or
              (posture == "run" and dash) or (posture == "behind" and evade) or
              (uppercut and (tick == 30 or tick >= 34 and tick < 37)))
        press(":edge:joy:JOY1", "P1 Left", (posture == "jump_back" and leap) or
              (posture == "backhop" and dash))
        press(":edge:joy:JOY1", "P1 Down", uppercut and tick >= 32 and tick < 37)
        press(":edge:joy:JOY1", "P1 A", evade or (uppercut and tick == 35))
        press(":edge:joy:JOY1", "P1 B", evade)
    end
    if special_plan then
        if os.getenv("SAMSHO4_GUARD_BACK_FACING")=="1" and tick>=33 and tick<=36 then
            memory:write_u8(p2+0x0f,(memory:read_u8(p2+0x0f)&0xfd)|(memory:read_u8(p1+0x0f)&2))
        end
        if os.getenv("SAMSHO4_SYSTEM_CONTACT") == "1" and distance == "near" and button == "D"
                and tick >= 34 and tick < 100 and memory:read_u16(p2+0x22) <= 1 then
            memory:write_u16(p2+0x2e,memory:read_u16(p1+0x2e)+8)
        end
        -- Optional late target displacement distinguishes live-target teleports
        -- from positions latched when the command began. Ordinary captures
        -- leave the arcade's actors untouched here.
        if tick == 65 and os.getenv("SAMSHO4_TELEPORT_TARGET_STEP") then
            memory:write_u16(p2 + 0x2e, memory:read_u16(p2 + 0x2e) + tonumber(os.getenv("SAMSHO4_TELEPORT_TARGET_STEP")))
        end
        if tornado_capture and guard then
            press(":edge:joy:JOY2", "P2 Right", tick >= 32 and tick < 160)
            press(":edge:joy:JOY2", "P2 Down", tick >= 32 and tick < 160)
        end
        if special_invulnerable and distance == "far" then
            if tick >= 30 and tick < 250 then
                memory:write_u8(p2 + 0x0e, memory:read_u8(p2 + 0x0e) | 0x40)
            elseif tick == 250 then
                memory:write_u8(p2 + 0x0e, memory:read_u8(p2 + 0x0e) & 0xbf)
            end
        end
        -- Issen (B+C+D) exists only in a Rage Explosion (A+B+C), whose
        -- animation lasts 80 to 111 fields; B+C+D follows at field 160.
        local start = setup == "air" and 50 or (setup == "run" and 41 or (setup == "issen" and 160 or 32))
        local special_step = setup == "rage" and 3 or special_step
        local key = math.floor((tick - start) / special_step) + 1
        local direction = key > 0 and key <= #motion and tonumber(motion:sub(key, key)) or 5
        if os.getenv("SAMSHO4_SYSTEM_HOLD_DIRECTION") == "1" and key > #motion and tick < 100 then
            direction = tonumber(motion:sub(-1))
        end
        if setup == "run" and (tick == 30 or tick >= 34 and tick < start) then direction = 6 end
        local turn_at=tonumber(setup:match("^turn(%d+)$"))
        if turn_at and tick>=turn_at and tick<100 then direction=direction==4 and 6 or 4 end
        local escape_at=tonumber(setup:match("^escape(%d+)$"))
        if escape_at then press(":edge:joy:JOY2","P2 Up",tick>=escape_at and tick<escape_at+4) end
        if setup == "air" and tick >= 32 and tick < 36 then direction = 8 end
        local active = key == #motion and (tick - start) % special_step >= special_delay
        if setup == "rapid" and tick >= start and tick < start + rapid_fields then
            direction = rapid_neutral and 5 or 6
            active = (tick - start) % rapid_period < rapid_period/2
        end
        if setup == "charge" then active = tick >= start and tick < start + charge_fields end
        if setup == "hurt" then
            press(":edge:joy:JOY2", "P2 C", tick >= 31 and tick < 34)
            active = tick >= 44 and tick < 85 and tick % 4 < 2
        end
        press(":edge:joy:JOY1", "P1 Up", direction >= 7)
        press(":edge:joy:JOY1", "P1 Down", direction <= 3)
        press(":edge:joy:JOY1", "P1 Right", direction % 3 == 0)
        press(":edge:joy:JOY1", "P1 Left", direction % 3 == 1)
        for _, slash in ipairs({"A", "B", "C", "D"}) do
            press(":edge:joy:JOY1", "P1 " .. slash, active and button:find(slash, 1, true) ~= nil or
                  setup == "issen" and tick >= 30 and tick < 34 and slash ~= "D")
        end
        if setup:sub(1,7)=="recover" then
            local state=memory:read_u16(p2+0x22)
            if not recovery_start[index] and (state==0x65 or state==0x67 or state==0x66 or state==0x68) then
                recovery_start[index]=tick
                if os.getenv("SAMSHO4_RECOVERY_TURN")=="1" then memory:write_u8(p2+0xf,memory:read_u8(p2+0xf)~2) end
                if os.getenv("SAMSHO4_RECOVERY_CLEAR_ATTACKER")=="1" then memory:write_u16(p1+0x2e,70) end
                if os.getenv("SAMSHO4_RECOVERY_HP") then memory:write_u16(p2_life,tonumber(os.getenv("SAMSHO4_RECOVERY_HP"))) end
                if os.getenv("SAMSHO4_RECOVERY_TURN_ATTACKER") then memory:write_u16(p1+0x2e,memory:read_u16(p2+0x2e)+tonumber(os.getenv("SAMSHO4_RECOVERY_TURN_ATTACKER"))) end
            end
            local delay=tonumber(setup:match("delay(%d+)")) or (setup:find("late") and 10 or 0)
            local duration=tonumber(setup:match("len(%d+)")) or (setup:find("tap") and 1 or 6)
            local active=recovery_start[index] and tick>=recovery_start[index]+delay and tick<recovery_start[index]+delay+duration
            if setup:find("held") then active=tick>=100 and (not recovery_start[index] or tick<recovery_start[index]+duration) end
            press(":edge:joy:JOY2","P2 Up",active and setup:find("up")~=nil)
            press(":edge:joy:JOY2","P2 Left",active and setup:find("left")~=nil)
            press(":edge:joy:JOY2","P2 Right",active and setup:find("right")~=nil)
            local healing=setup:find("heal")~=nil
            press(":edge:joy:JOY2","P2 Down",active and (healing or setup:find("down")~=nil))
            if healing then
                local buttons=setup:match("heal([ABCD]+)") or "ABCD"
                local attack=active and (not setup:find("spam") or tick%2==0)
                for _,key in ipairs({"A","B","C","D"}) do
                    press(":edge:joy:JOY2","P2 "..key,attack and buttons:find(key,1,true)~=nil)
                end
            end
        end
    end
    if finish_capture and tick>=650 and tick<1800 and memory:read_u16(p2_life)>0 and os.getenv("SAMSHO4_FINISH_BARE")=="1" then
        memory:write_u8(0x10841d,memory:read_u8(0x10841d)|1)
        memory:write_u8(0x10861d,memory:read_u8(0x10861d)|1)
    end
    if finish_capture and tick >= (finish_air and 720 or 700) and tick < 1800 then
        local hp = memory:read_u16(p2_life)
        if hp > 0 and memory:read_u16(p2+0x22) <= 1 then
            memory:write_u16(p2_life, 1)
            if memory:read_u16(p1+0x22) <= 1 then
                memory:write_u16(p1+0x2e,285);memory:write_u16(p2+0x2e,finish_far and 440 or 318)
            end
        end
        local last_button = os.getenv("SAMSHO4_FINISH_BUTTON") or "C"
        local phase = tick % 60
        if finish_air then
            press(":edge:joy:JOY1","P1 Up",hp > 0 and phase >= 26 and phase < 30)
            press(":edge:joy:JOY2","P2 Up",hp > 0 and phase >= (compact_fighter and 20 or 28) and phase < (compact_fighter and 24 or 32))
            if compact_fighter and phase >= 40 and phase < 66 then memory:write_u16(p2+0x2e,memory:read_u16(p1+0x2e)+8) end
        end
        if finish_far and phase >= 2 and phase < 6 then memory:write_u16(p2+0x2e,329) end
        local shoot = finish_air and phase >= 41 and phase < 46 or not finish_air and phase < 5
        for _,button in ipairs({"A","B","C","D"}) do
            press(":edge:joy:JOY1", "P1 "..button, last_button == button and hp > 0 and shoot)
        end
        if tick % 2 == 0 then sprite_dump(string.format("%s/finish-%04d.bin", output, tick)) end
    end
    if finish_no_contest and tick>700 and memory:read_u16(p2+0x22)==0x2e1 then
        if not no_contest_start then no_contest_start=tick end
        local elapsed=tick-no_contest_start-40
        local motion={2,5,2,8,6,5,6}
        local key=elapsed>=0 and math.floor(elapsed%60/3)+1 or 0
        local direction=motion[key] or 5
        press(":edge:joy:JOY1","P1 Down",direction==2)
        press(":edge:joy:JOY1","P1 Up",direction==8)
        press(":edge:joy:JOY1","P1 Right",direction==6)
        press(":edge:joy:JOY1","P1 C",key==7)
    end
    if timelines[index] then
        local masks={0,0}
        for _,event in ipairs(timelines[index]) do
            if tick>=event[1] and tick<event[2] then masks[1]=masks[1]|event[3];masks[2]=masks[2]|event[4] end
        end
        if os.getenv("SAMSHO4_PICKUP_CONTROL")=="1" and index==#cases and tick>=140 then
            masks[1]=0
            if memory:read_u8(0x10841d)&1~=0 then
                for address=0x100800,0x107e00,0x100 do
                    if memory:read_u32(address+0x10)==0x4554432d and memory:read_u16(address+0x14)==0x3032 and memory:read_u32(address+0xda)==p1 and memory:read_u16(address+0x1c)~=0 then
                        local gap=memory:read_u16(address+0x2e)-memory:read_u16(p1+0x2e)
                        masks[1]=math.abs(gap)<=20 and (tick%8<4 and 18 or 2) or (gap<0 and 4 or 8)
                    end
                end
            end
        end
        local labels={"Up","Down","Left","Right","A","B","C","D"}
        for port=1,2 do for bit,label in ipairs(labels) do
            press(":edge:joy:JOY"..port,"P"..port.." "..label,masks[port]&(1<<(bit-1))~=0)
        end end
        if combo_routes[index] and tick>=36 and tick<330 then
            local column=memory:read_u8(0x108412+0x6e)
            local queued=memory:read_u8(0x108412+0x69)
            local request=memory:read_u16(p1+0x20)
            local can_queue=memory:read_u16(p1+0x7c)&0x100~=0 or memory:read_u8(0x108512)~=0
            local mask=(request>=0x139 and request<=0x15f) and queued==0 and can_queue and tick%4==0 and combo_routes[index][column+1] or 0
            for bit,label in ipairs(labels) do press(":edge:joy:JOY1","P1 "..label,mask&(1<<(bit-1))~=0) end
        end
        press(":edge:joy:START","1 Player Start",masks[1]&256~=0)
        press(":edge:joy:START","2 Players Start",masks[2]&256~=0)
        control_trace:write(string.pack("<I2I2",index,tick),memory:read_range(0x108412,0x108811,8))
    end
    if tornado_trace and tick >= 35 and tick < 250 then
        local child
        for address = 0x100800, 0x107e00, 0x100 do
            if memory:read_u32(address + 0x10) == 0x53454e50 and
               memory:read_u16(address + 0x1c) == 0x11 then
                child = memory:read_range(address, address + 0xff, 8)
            end
        end
        if child then
            tornado_trace:write(string.pack("<I2I2", index, tick), child)
            local pointer = string.unpack(">I4", child, 0x4e + 1)
            if ((pointer >= 0x20b20e and pointer <= 0x20b2f6) or
                (pointer >= 0x208836 and pointer <= 0x208868)) and not tornado_seen[pointer] then
                local key = string.format("tornado-%08x", pointer)
                sprite_dump(output .. "/" .. key .. ".bin")
                local actor = assert(io.open(output .. "/" .. key .. ".actor", "wb"))
                actor:write(child)
                actor:close()
                tornado_seen[pointer] = true
            end
        end
    end
    if effects then
        if tick >= 24 and tick <= 75 then
            sprite_dump(string.format("%s/fx-%d-%02d.bin",output,index,tick))
        end
        return
    end
    if tick < 22 or sound_only then return end
    local first = memory:read_range(p1, p1 + 0xff, 8)
    local second = memory:read_range(p2, p2 + 0xff, 8)
    if os.getenv("SAMSHO4_WEAPON_TRACE")=="1" then
        local f=assert(io.open(output.."/weapons.bin","ab"));local current={}
        for address=0x100800,0x107e00,0x100 do
            if memory:read_u32(address+0x10)==0x4554432d and memory:read_u16(address+0x14)==0x3032 and memory:read_u16(address+0x1c)~=0 then
                local actor=memory:read_range(address,address+0xff,8);current[address]=actor
                f:write(string.pack("<I2I2",index,tick),actor)
                -- LSPC still displays the previous actor update on this field.
                local visible=previous_weapons[address]
                if visible and previous then
                    local key=string.format("weapon-%08x",string.unpack(">I4",visible,0x4f))
                    if not seen[key] then
                        seen[key]=1;sprite_dump(output.."/"..key..".bin")
                        for suffix,data in pairs({origin=string.pack("<I2I2",index,tick-1),actor=visible,anchor=previous[1],owner=previous[string.unpack(">I4",visible,0xdf)==0x108412 and 1 or 2]}) do
                            local metadata=assert(io.open(output.."/"..key.."."..suffix,"wb"));metadata:write(data);metadata:close()
                        end
                    end
                end
            end
        end
        previous_weapons=current;f:close()
    end
    -- Projectiles and other helpers spawned by a move are separate actors.
    -- Record every one that was not already alive before the command began.
    if child_trace then
        -- Retired helper slots keep their old tag. Skip only slots that were
        -- already animating, or that still hold exactly the same bytes.
        local tag=function(data) return data:sub(17,24) end
        for address=0x100800,0x107f00,0x100 do
            if address~=p1 and address~=p2 then
                local data=memory:read_range(address,address+0xff,8)
                local old=child_base[address]
                if tick<=25 then child_base[address]={data=data}
                elseif tick<=29 then
                    if old and old.data~=data then old.live=true end
                    child_base[address]={data=data,live=old and old.live}
                elseif old and tag(old.data)==tag(data) and (old.live or old.data==data) then
                else
                    child_base[address]=nil
                    if memory:read_u16(address+0x1c)~=0 and memory:read_u8(address+0x10)~=0 then
                        child_trace:write(string.pack("<I2I2I4",index,tick,address),data)
                    end
                end
            end
        end
    end
    log:write(string.pack("<I2I2I2I2", index, tick, memory:read_u16(p1_life), memory:read_u16(p2_life)))
    log:write(first, second)
    if os.getenv("SAMSHO4_PURSUIT_TRACE")=="1" then
        local f=assert(io.open(output.."/pursuit-control.bin","ab"))
        f:write(string.pack("<I2I2",index,tick),memory:read_range(0x108412,0x108611,8));f:close()
    end
    if recovery_control then recovery_control:write(string.pack("<I2I2",index,tick),memory:read_range(0x108612,0x108811,8)) end
    if healing_visuals then
        for address=0x100800,0x107e00,0x100 do
            if memory:read_u32(address+0x10)==0x6c696665 and memory:read_u32(address+0x14)==0x20757021 then
                healing_visuals:write(string.pack("<I2I2",index,tick),memory:read_range(address,address+0xff,8))
                sprite_dump(string.format("%s/healing-%03d.bin",output,tick))
            end
        end
    end
    if modifier or (special_plan and os.getenv("SAMSHO4_SPECIAL_TRACE_ONLY") == "1") then return end
    -- Snapshot both colors and sprite columns on the first appearance of
    -- each script record. Use a different key for each player's graphics.
    local actors = previous or {first, second}
    if visuals then
        local active = os.getenv("SAMSHO4_VISUAL_ALWAYS") == "1"
        for strip = 111, 320 do
            local vertical = vram(0x8200 + strip)
            if vertical & 64 == 0 and vertical & 63 ~= 0 and vertical ~= 0x5555 then
                local palette = (vram(strip*64+1) >> 8) & 0xff
                if palette == 0x30 or (palette >= 0x84 and palette < 0xa0) then active = true; break end
            end
        end
        local snapshot = active and tick or 0
        visuals:write(string.pack("<I2I2I2", index, tick-1, snapshot), actors[1])
        if active then sprite_dump(string.format("%s/visual-%02d-%03d.bin",output,index,tick)) end
    end
    previous = {first, second}
    for side, actor in ipairs(actors) do
        local pointer = string.unpack(">I4", actor, 0x4e + 1)
        local key = string.format("%d-%08x", side, pointer)
        local count = seen[key] or 0
        if pointer > 0 and pointer ~= 0xffffffff and count < 4 then
            seen[key] = count + 1
            key = key .. "-" .. count
            sprite_dump(output .. "/" .. key .. ".bin")
            local metadata = assert(io.open(output .. "/" .. key .. ".actor", "wb"))
            metadata:write(actor)
            metadata:close()
        end
    end
end)
