local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/transitions/'
local function frames(n,k) for i=1,n do joypad.set(1,k or {});emu.frameadvance() end end
local function shot(name)
 for _,kind in ipairs({'cpu','ppu'}) do
  local f=assert(io.open(root..name..'.'..kind,'wb'));local read=kind=='cpu' and memory.readbyte or ppu.readbyte
  for a=0,(kind=='cpu' and 65535 or 16383) do f:write(string.char(read(a))) end;f:close()
 end
 gui.savescreenshotas(root..name..'.png')
end
emu.speedmode('maximum');frames(240)
local sounds=assert(io.open(root..'sounds.txt','w'));local tick=0
memory.registerexec(0xc248,function() sounds:write(tick..' '..memory.getregister('a')..'\n') end)
for i=1,200 do tick=i;frames(1,i<=20 and {start=true} or {});if i%4==0 then shot(string.format('count-%03d',i)) end end
frames(20,{start=true});frames(180);frames(20,{A=true});frames(180)
frames(20,{right=true});frames(30);frames(20,{A=true});frames(180);shot('game')
memory.writebyte(0x600,120);memory.writebyte(0x0f,1)
local trace=assert(io.open(root..'stun.bin','wb'))
for i=1,240 do
 tick=200+i;frames(1,(i<=20 or (i>100 and i<=120)) and {start=true} or {})
 for a=0,0x7ff do trace:write(string.char(memory.readbyte(a))) end
 if i%20==0 then shot(string.format('stun-%03d',i)) end
end
trace:close()
local exit=nil
for i=2,127 do if memory.readbyte(0x400+i)==16 then exit=i;break end end
assert(exit,'No exit')
memory.writebyte(0x480,memory.readbyte(0x480+exit));memory.writebyte(0x500,memory.readbyte(0x500+exit))
for i=1,480 do tick=500+i;frames(1,{up=true});if i%8==0 then shot(string.format('exit-%03d',i)) end end
for i=1,300 do tick=1000+i;frames(1,i<=20 and {A=true} or {});if i%8==0 then shot(string.format('route-%03d',i)) end end
sounds:close()
local f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
