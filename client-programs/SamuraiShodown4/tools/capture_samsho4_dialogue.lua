-- Capture the original English MVS speech bubbles for the supported matchups.
if ss4_route then return end
ss4_route=true
local m=manager.machine
local mem=m.devices[":maincpu"].spaces.program
local ports=m.ioport.ports
local f,last,page=0,0,1
local output=assert(os.getenv("SAMSHO4_CAPTURE_DIR"))
local capture_amakusa_stage=os.getenv("SAMSHO4_CAPTURE_AMAKUSA_STAGE")=="1"
local screen=m.screens[":screen"]
local name=os.getenv("SAMSHO4_FIGHTER")
local fields={
    amakusa={1848,3624,5448,8976,13992,16680,18648},
    haohmaru={1830,4020,5832,7536,9324,11112,13308,16224,18468},
    genjuro={5760,7608,9492,11424,14076,16956,19092},
    kazuki={1830,3648,5424,13152,15972,18060},
    jubei={1830,8052,10248,12336,14904,18108,20700},
    sogetsu={1848,3696,5592,9456,14496,17376,19584},
    kyoshiro={1830,5496,7224,9072,11148,13476,16344,18696},
    ukyo={1830,7560,11592,13920,16704,18732},
    shizumaru={5568,9312,11064,13440,16272,18876},
    charlotte={1830,3636,5448,7224,9108,13332,16152,18576},
    gaira={1848,5760,11808,14400,17448},
    hanzo={1824,4008,5856,11808,14040,16920,19176},
}
local pages=assert(fields[name])
local endings={
    amakusa={20520,20808,20952,21240,21384,21528,21672,21816,21960,22104,22248,22392,22536,22680,22824,22968},
    hanzo={21480,21720,21960,22200,22320,22440,22560,22680,22800,22920,23040,23280,23520,24000,24240},
    gaira={22200,22440,22920,23160,23280,23640,23880,24000,24120,24360,24480,24600,24720,24840,24960,25200,25320,25440,25680,25920},
    haohmaru={21336,21456,21696,21936,22176,22296,22536,22656,22776,23016,23136,23256},
    genjuro={22092,22332,22452,22572,22692,22812,23052,23172,23448,23688,23808,23928,24168,24288,24408,24648},
    kazuki={20940,21180,21300,21540,21660,21780,22020,22140,22260,22500,22620,22860,22980,23220},
    jubei={23688,23928,24048,24168,24288,24528,24768,24888,25008,25128,25248,25488,25608,25968,26208},
    sogetsu={21000,21192,21576,21768,22344,22536,22728,22920,23112,23304,23496,23688,23880,24072,24264,24648,24840,25032,25320,25512,25704,25896,26088},
    kyoshiro={21648,21768,22368,22728,23196},
    ukyo={21396,21636,21756,21876,21996,22116,22476,22956,23196},
    shizumaru={21480,21600,21840,21960,22080,22320,22560,22680,22920,23040,23400,23568,23808,23928},
    charlotte={21276,21396,21756,21876,21996,22116,22356,22476,22596,22836,22956,23196},
}
local ending=assert(endings[name])
local ending_page=1
local routes={amakusa={"Up","Left"},hanzo={"Left","Down","Down"},gaira={"Left","Left","Down"},haohmaru={},genjuro={"Left"},kazuki={"Up"},jubei={"Down","Down"},sogetsu={"Up","Left","Left"},kyoshiro={"Left","Left","Down","Down"},ukyo={"Left","Down"},shizumaru={"Right","Down"},charlotte={"Right","Up"}}
local route=assert(routes[name])
local function vram(index)
 mem:write_u16(0x3c0000,index)
 return mem:read_u16(0x3c0000)
end
local function sprite_dump(path)
 local file=assert(io.open(path,"wb"))
 for i=0,4095 do file:write(string.pack("<I2",mem:read_u16(0x400000+i*2))) end
 for i=0,381 do
  file:write(string.pack("<I2I2I2",vram(0x8000+i),vram(0x8200+i),vram(0x8400+i)))
  for j=0,63 do file:write(string.pack("<I2",vram(i*64+j))) end
 end
 file:close()
end
local function press(port,button,active) ports[port].fields[button]:set_value(active and 1 or 0) end
local battle, stage_page=0,1
local pan=tonumber(os.getenv("SAMSHO4_STAGE_PAN"))
local pan_page, last_pan_battle=1,0
local function pan_fighters(center)
 local left,right
 for addr=0x100000,0x107f00,0x100 do
  if mem:read_u32(addr+0x10)==0x46494748 then
   local side=mem:read_u8(addr+0x08)
   if side==0x41 then left=addr
   elseif side==0x51 then right=addr end
  end
 end
 if not left or not right then return end
 mem:write_u16(left+0x2e,center-80)
 mem:write_u16(right+0x2e,center+80)
 return true
end
local tap=mem:install_write_tap(0x320000,0x320001,"battle",function(_,data,mask)
 if mask&0xff00==0 then return end
 local command=data>>8
 if command==0x29 then last=f end
 if command==0x2a then battle=f end
end)
emu.register_frame_done(function()
 f=f+1
 assert(tap)
 press(":AUDIO_COIN","Coin 1",f==820)
 press(":edge:joy:START","1 Player Start",f==880)
 for _,d in ipairs({"Left","Right","Up","Down"}) do
  local active=false
  for i,v in ipairs(route) do active=active or (v==d and f==1063+10*(i-1)) end
  press(":edge:joy:JOY1","P1 "..d,active)
 end
 press(":edge:joy:JOY1","P1 A",f==1020 or (f>=1120 and f<1560 and f%30<3))
 if capture_amakusa_stage and f==14231 then
  sprite_dump(output.."/neo-14231.bin")
  os.exit(0)
 end
 if pan and battle>0 then
  local age=f-battle
  if battle~=last_pan_battle then
   local panned=age>=16 and age<=62 and pan_fighters(pan)
   if age==62 then
    assert(panned, "Stage pan could not find both fighters")
    sprite_dump(string.format("%s/pan-%02d.bin",output,pan_page))
    screen:snapshot(string.format("%s/pan-%02d.png",output,pan_page))
    last_pan_battle=battle
    pan_page=pan_page+1
    if pan_page==8 then os.exit(0) end
   end
  elseif age<=79 then
   pan_fighters(320)
  end
 end
 if f==pages[page] then
  screen:snapshot(string.format("%s/battle-%02d.png",output,page))
  sprite_dump(string.format("%s/talk-%02d.bin",output,page))
  page=page+1
 end
 if page>stage_page and battle>pages[stage_page] and f==battle+60 then
  sprite_dump(string.format("%s/stage-%02d.bin",output,stage_page))
  stage_page=stage_page+1
 end
 if f==ending[ending_page] then
  screen:snapshot(string.format("%s/ending-%02d.png",output,ending_page))
  ending_page=ending_page+1
  if not ending[ending_page] then os.exit(0) end
 end
 -- End each round after the announcer so the arcade selects the next matchup.
 if last>0 and f==last+60 then mem:write_u16(0x108642,0) end
end)
