local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/characters/'
local function frames(n,k) for i=1,n do joypad.set(1,k or {});emu.frameadvance() end end
local function shot(name)
 for _,kind in ipairs({'cpu','ppu'}) do
  local f=assert(io.open(root..name..'.'..kind,'wb'));local read=kind=='cpu' and memory.readbyte or ppu.readbyte
  for a=0,(kind=='cpu' and 65535 or 16383) do f:write(string.char(read(a))) end;f:close()
 end
 gui.savescreenshotas(root..name..'.png')
end
emu.speedmode('maximum');frames(240);frames(20,{start=true});frames(180);frames(20,{start=true});frames(180);frames(20,{A=true});frames(180)
local menu=savestate.create();savestate.save(menu)
for _,dir in ipairs({'up','right','down','left'}) do
 savestate.load(menu);local keys={};keys[dir]=true;frames(20,keys);frames(30);shot(dir..'-menu')
 frames(20,{A=true});frames(180);shot(dir..'-game')
 local log=assert(io.open(root..dir..'-motion.txt','w'))
 for i=1,12 do frames(1,{left=true});log:write(memory.readbyte(0x480)..' '..memory.readbyte(0x500)..'\n') end;log:close()
end
local f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
