-- Fresh-reset whole work-iteration captures. Host verification only.
local f=assert(io.open(root..'/mainloop.bin','wb'));f:write('SPYLOP01')
local epoch=0;local io_epoch=0;local pending=nil
local written=0;local interrupted=0;local device=0
local function le(v,n)
 local t={};for i=1,n do t[i]=string.char(v%256);v=math.floor(v/256) end
 return table.concat(t)
end
local function picture()
 return ppu.readbyterange(0x2000,2048)..ppu.readbyterange(0x3f00,32)
end
local function finish(value)
 if pending then
  local p=pending
  if p.epoch~=epoch then interrupted=interrupted+1
  elseif p.io_epoch~=io_epoch then device=device+1
  else
   assert(memory.getregister('s')==p.stack or value==1,'Unexpected iteration stack')
   f:write(le(p.frame,4)..le(p.cycles,4)..string.char(p.a,p.x,p.y,value)..le(#p.pads/3,2)..
    p.ram..p.video..memory.readbyterange(0,2048)..picture()..p.pads)
   written=written+1
  end
  pending=nil
 end
end
for _,pc in ipairs({0x8066,0x930c}) do
 memory.registerexec(pc,function()epoch=epoch+1 end)
end
for _,pc in ipairs({0xd159,0xd1c8,0xd1ec,0xd210,0xff6f}) do
 memory.registerexec(pc,function()io_epoch=io_epoch+1 end)
end
memory.registerexec(0x80ee,function()
 if pending then pending.pads=pending.pads..memory.readbyterange(9,3) end
end)
memory.registerexec(0x9a52,function()
 finish(0)
 pending={frame=emu.framecount(),cycles=debugger.getcyclescount(),a=memory.getregister('a'),
  x=memory.getregister('x'),y=memory.getregister('y'),stack=memory.getregister('s'),
  epoch=epoch,io_epoch=io_epoch,ram=memory.readbyterange(0,2048),video=picture(),pads=''}
end)
memory.registerexec(0x9a16,function()finish(1)end)
local function frames(n,pad)
 for i=1,n do joypad.set(1,pad or {});joypad.set(2,{});emu.frameadvance() end
end
emu.speedmode('maximum')
frames(300);frames(20,{start=true});frames(180)
frames(20,{start=true});frames(180);frames(20,{A=true});frames(120)
frames(120,{right=true});frames(120,{down=true});frames(120,{left=true})
f:close()
local c=assert(io.open(root..'/counts.txt','w'))
c:write(string.format('written %d\nfiltered_interrupt %d\nfiltered_device %d\n',written,interrupted,device));c:close()
local d=assert(io.open(root..'/done','w'));d:write('ok\n');d:close()
