-- Trace the original level-one update tables and background writes.
local source=debug.getinfo(1,'S').source:sub(2):gsub('\\','/')
local root=source:match('^(.*)/[^/]+$')..'/../build/monsters/'
local function dump(name,read,start,count)
 local f=assert(io.open(root..name,'wb'))
 for a=start,start+count-1 do f:write(string.char(read(a))) end
 f:close()
end
local function frames(n,keys)
 for i=1,n do joypad.set(1,keys or {});emu.frameadvance() end
end
emu.speedmode('maximum')
frames(240);frames(20,{start=true});frames(180)
frames(20,{start=true});frames(180);frames(20,{A=true});frames(180)
frames(20,{right=true});frames(30);frames(20,{A=true});frames(180)
dump('mapped.cpu',memory.readbyte,0,65536)
local ram=assert(io.open(root..'ram.bin','wb'))
local changes=assert(io.open(root..'writes.csv','w'))
changes:write('frame,address,value,pc,x,y,a\n')
local frame=0
memory.registerwrite(0x400,0x300,function(address,size,value)
 if frame<16 then
  changes:write(string.format('%d,%04x,%02x,%04x,%02x,%02x,%02x\n',frame,address,value or 0,
   memory.getregister('pc'),memory.getregister('x'),memory.getregister('y'),memory.getregister('a')))
 end
end)
for tick=0,600 do
 frame=tick
 for a=0,2047 do ram:write(string.char(memory.readbyte(a))) end
 if tick%60==0 then
  dump(string.format('%03d.ppu',tick),ppu.readbyte,0,16384)
  gui.savescreenshotas(root..string.format('%03d.png',tick))
 end
 joypad.set(1,{});emu.frameadvance()
end
changes:close();ram:close()
local f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
