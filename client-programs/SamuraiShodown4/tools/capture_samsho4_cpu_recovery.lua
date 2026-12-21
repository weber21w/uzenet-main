-- Execute the MVS SINGLE recovery selector. The matrix seeds a flat downed
-- state and the weighted bucket, then leaves selection and controls to the ROM.
if samsho4_cpu_recovery_started then return end
samsho4_cpu_recovery_started=true
local output=assert(os.getenv('SAMSHO4_CAPTURE_DIR'))
local cpu=manager.machine.devices[':maincpu']
local memory=cpu.spaces['program']
local ports=manager.machine.ioport.ports
local frame,index,tick=0,0,0
local human,opponent,brain
local roster={0,7,16,12,17,5,6,9,14,10,3,11,13}
local side=tonumber(os.getenv("SAMSHO4_CPU_DOWN_SIDE")) or 0
local personality=tonumber(os.getenv("SAMSHO4_CPU_PERSONALITY"))
local stride=150
local fields=assert(io.open(output..'/fields.bin','wb'))
local events=assert(io.open(output..'/events.txt','w'))
local bucket_tap=memory:install_write_tap(0x100800,0x107fff,'recovery bucket',function(a,v,mask)
 if brain and a==brain+0xd2 and cpu.state.PC.value==0x31f0a and index>0 then
  events:write(string.format('%d %d bucket %x %x %x\n',index,tick,v,mask,cpu.state.D6.value))
  return ((index-1)%8)*256 | (v&0xff)
 end
end)
local input_tap=memory:install_write_tap(0x108378,0x10837b,'recovery controls',function(a,v,mask)
 if index>0 and cpu.state.PC.value==0xb962 then
  events:write(string.format('%d %d input %x %x %x %x\n',index,tick,v,mask,cpu.state.D0.value,cpu.state.A4.value))
 end
end)
local function press(port,key,on)ports[port].fields[key]:set_value(on and 1 or 0)end
emu.register_frame_done(function()
 frame=frame+1;assert(bucket_tap and input_tap)
 press(':AUDIO_COIN','Coin 1',frame==820 or frame==840 or frame==860 or frame==900 or frame==940)
 press(':edge:joy:START','1 Player Start',frame==880)
 press(':edge:joy:JOY1','P1 A',frame>=1000 and frame<1600 and frame%15<5)
 if frame<2500 then return end
 if not brain then
  human=memory:read_u32(0x108330);opponent=memory:read_u32(0x108334)
  for a=0x100800,0x107f00,256 do
   if memory:read_u32(a)==0x30774 then brain=a end
  end
  assert(brain,'Missing real SINGLE AI actor')
  events:write(string.format('actors %x %x %x\n',human,opponent,brain))
  local rom=assert(io.open(output..'/selector-rom.bin','wb'))
  rom:write(memory:read_range(0x48c1c,0x48c81,8));rom:close()
 end
 local elapsed=frame-2500
 index=elapsed//stride+1;tick=elapsed%stride
 if index>104 then fields:close();events:close();os.exit(0) end
 if tick==0 then
  memory:write_u16(opponent+0x1e,roster[(index-1)//8+1])
  memory:write_u16(opponent+0x20,0x349);memory:write_u16(opponent+0xfe,0xffff)
  memory:write_u32(opponent,0x4f7b8)
  memory:write_u32(opponent+0x2e,350*65536);memory:write_u32(opponent+0x32,0)
  memory:write_u32(opponent+0x36,0);memory:write_u8(opponent+0xf,2)
  memory:write_u16(opponent+0x88,0);memory:write_u16(human+0x88,0);memory:write_u8(0x108618,0);memory:write_u8(0x10861c,0);memory:write_u8(0x108619,4);memory:write_u8(0x10861d,(memory:read_u8(0x10861d)&~0x40)|(side*0x40))
  memory:write_u32(0x10865e,0x3c00);memory:write_u16(0x108642,100)
  memory:write_u16(0x108442,252);memory:write_u16(0x108368,0x5900)
  memory:write_u32(human+0x2e,230*65536);memory:write_u32(human+0x36,0)
  memory:write_u8(0x108419,0);memory:write_u16(human+0x20,0);memory:write_u16(human+0xfe,0xffff);memory:write_u32(human,0x49e86)
  if personality then memory:write_u16(brain+0xc4,personality) end
  memory:write_u16(brain+0xc0,0);memory:write_u16(brain+0xc2,0)
  memory:write_u16(brain+0xda,0);memory:write_u8(brain+0xce,0);memory:write_u8(brain+0xcd,0)
  memory:write_u8(brain+0xd9,0)
 end
 fields:write(string.pack('<I2I2',index,tick),memory:read_range(opponent,opponent+0xff,8),memory:read_range(brain+0xc0,brain+0xff,8),memory:read_range(0x108612,0x108811,8),memory:read_range(0x108378,0x10837b,8))
end)
