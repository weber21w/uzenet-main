local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/menu-effects/'
local function frames(n,k) for i=1,n do joypad.set(1,k or {});emu.frameadvance() end end
local function shot(name)
 for _,kind in ipairs({'cpu','ppu'}) do
  local f=assert(io.open(root..name..'.'..kind,'wb'));local read=kind=='cpu' and memory.readbyte or ppu.readbyte
  for a=0,(kind=='cpu' and 65535 or 16383) do f:write(string.char(read(a))) end;f:close()
 end
 gui.savescreenshotas(root..name..'.png')
end
emu.speedmode('maximum');frames(240);shot('title')
local palettes=assert(io.open(root..'title-palettes.bin','wb'))
for i=1,256 do
 for a=0x3f00,0x3f1f do palettes:write(string.char(ppu.readbyte(a))) end
 frames(1)
end
palettes:close()
frames(20,{start=true});frames(180);shot('players')
frames(20,{start=true});frames(180);frames(20,{A=true});frames(180)
frames(20,{right=true});frames(30);frames(20,{A=true});frames(180)
shot('game');frames(20,{start=true});frames(60);shot('pause')
frames(20,{start=true});frames(60)
local trace=assert(io.open(root..'shots.bin','wb'))
for i=1,180 do
 frames(1,{A=true,up=true})
 for a=0,0x7ff do trace:write(string.char(memory.readbyte(a))) end
end
trace:close()
memory.writebyte(0x500,8);memory.writebyte(0x21,0);memory.writebyte(0x41,128)
local wall=assert(io.open(root..'wall-shots.bin','wb'))
for i=1,60 do
 frames(1,{A=true,up=true})
 for a=0,0x7ff do wall:write(string.char(memory.readbyte(a))) end
end
wall:close()
local f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()

