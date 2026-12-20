-- Included only by capture_reference.py --scheduler. Verification data only.
-- API: https://fceux.com/web/help/LuaFunctionsList.html
local events=assert(io.open(root..'scheduler.csv','w'))
events:write('frame,pc,a,x,y,s,nmi_counter,cycles,requests,queue_count,wait_counter,pad1,pad2,service\n')
local video=assert(io.open(root..'video.bin','wb'))
video:write('SPYPPU01')
local lastmask=0
local video_pending=nil
local attribute_wait=false
local function packed(value,n)
 local bytes={}
 for i=1,n do bytes[i]=string.char(value%256);value=math.floor(value/256) end
 return table.concat(bytes)
end
local function picture()
 return ppu.readbyterange(0x2000,2048)..ppu.readbyterange(0x3f00,32)
end
memory.registerwrite(0x2001,function(address,size,value) lastmask=value end)
local function scheduler_event(pc)
 if pc==0x930C then
  video_pending={frame=emu.framecount(),cycles=debugger.getcyclescount(),
   mask=lastmask,ram=memory.readbyterange(0,2048),ppu=picture()}
 elseif pc==0x930B then
  assert(video_pending,'PPU return without entry')
  local p=video_pending
  video:write(packed(p.frame,4)..packed(p.cycles,4)..string.char(p.mask,lastmask)..
   p.ram..p.ppu..memory.readbyterange(0,2048)..picture())
  video_pending=nil
 end
 if pc==0x8FF2 then
  if attribute_wait then return end
  attribute_wait=true
 elseif pc==0x8FF8 then attribute_wait=false end
 events:write(string.format('%d,%04X,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n',
  emu.framecount(),pc,memory.getregister('a'),memory.getregister('x'),memory.getregister('y'),
  memory.getregister('s'),memory.readbyte(0x0C),debugger.getcyclescount(),memory.readbyte(7),
  memory.readbyte(0x81),memory.readbyte(0x84),memory.readbyte(9),memory.readbyte(10),memory.readbyte(0x7A)))
end
local function scheduler_close()
 assert(not video_pending,'Unfinished PPU update at capture end')
 events:close()
 video:close()
end
