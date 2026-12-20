-- Whole original CD06 calls with actual status reads and register requests.
local f=assert(io.open(root..'/audio.bin','wb'));f:write('SPYAUD01')
local pending=nil;local written=0;local requests=0
local function le(v,n)
 local t={};for i=1,n do t[i]=string.char(v%256);v=math.floor(v/256) end
 return table.concat(t)
end
memory.registerexec(0xcd06,function()
 assert(not pending,'Nested original audio tick')
 pending={frame=emu.framecount(),cycles=debugger.getcyclescount(),a=memory.getregister('a'),
  x=memory.getregister('x'),y=memory.getregister('y'),stack=memory.getregister('s'),
  ram=memory.readbyterange(0,2048),seed=0,io='',reads=0}
end)
memory.registerexec(0xcd4e,function()
 if pending then
  assert(pending.reads==0,'Repeated status read');pending.reads=1
  pending.seed=memory.getregister('a')
  pending.io=pending.io..string.char(0,0x15,0x40,pending.seed)
 end
end)
for address=0x4000,0x4017 do
 memory.registerwrite(address,function(a,size,value)
  if pending then pending.io=pending.io..string.char(1,a%256,math.floor(a/256),value) end
 end)
end
memory.registerexec(0xcd32,function()
 assert(pending,'Audio return without entry');local p=pending
 assert(memory.getregister('s')==p.stack,'Audio stack mismatch')
 f:write(le(p.frame,4)..le(p.cycles,4)..string.char(p.a,p.x,p.y,p.seed)..le(#p.io/4,2)..
  p.ram..memory.readbyterange(0,2048)..p.io)
 written=written+1;requests=requests+#p.io/4;pending=nil
end)
local function frames(n,pad)
 for i=1,n do joypad.set(1,pad or {});joypad.set(2,{});emu.frameadvance() end
end
emu.speedmode('maximum')
frames(300);frames(20,{start=true});frames(180)
frames(20,{start=true});frames(180);frames(20,{A=true});frames(120)
frames(120,{right=true});frames(120,{down=true});frames(120,{left=true})
assert(not pending,'Unfinished audio tick');f:close()
local c=assert(io.open(root..'/counts.txt','w'))
c:write(string.format('written %d\nrequests %d\n',written,requests));c:close()
local d=assert(io.open(root..'/done','w'));d:write('ok\n');d:close()
