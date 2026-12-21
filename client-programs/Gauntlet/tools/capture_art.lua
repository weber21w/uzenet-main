-- Exercise the original loader with each numbered level and the attract-demo ID.
local source=debug.getinfo(1,'S').source:sub(2):gsub('\\','/')
local root=source:match('^(.*)/[^/]+$')..'/../build/art-check/'
local function dump(name,read,count)
 local f=assert(io.open(root..name,'wb'))
 for a=0,count-1 do f:write(string.char(read(a))) end
 f:close()
end
local function frames(n,keys)
 for i=1,n do joypad.set(1,keys or {});emu.frameadvance() end
end
local function check(value,message)
 if not value then
  local f=assert(io.open(root..'done.txt','w'));f:write('ERROR: '..message);f:close()
  error(message)
 end
end
emu.speedmode('maximum')
frames(240);frames(20,{start=true});frames(180)
frames(20,{start=true});frames(180);frames(20,{A=true});frames(180)
local menu=savestate.create();savestate.save(menu)
local requested=0
local selected=false
local captured=false
memory.registerexec(0xc749,function()
 if not selected then
  memory.setregister('a',requested)
  memory.writebyte(0xa8,requested)
  selected=true
 end
end)
-- Level 100 has a combination-entry gate before the map loader. Extraction
-- skips that UI only; the original map/graphics/object decoder still runs.
memory.registerexec(0xc77f,function()
 if requested==99 then memory.setregister('pc',0xc782) end
end)
memory.registerexec(0xc489,function()
 if selected and not captured then
  local name=string.format('%03d',requested)
  dump(name..'.cpu',memory.readbyte,65536)
  dump(name..'.ppu',ppu.readbyte,16384)
  captured=true
 end
end)
for _,level in ipairs({0,1,4}) do
 savestate.load(menu);requested=level;selected=false;captured=false
 frames(20,{right=true});frames(30);frames(20,{A=true})
 for wait=1,1200 do
  if captured then break end
  frames(1)
 end
 check(selected,'Level hook did not run')
 check(captured,'Level loader did not finish for '..level)
 check(memory.readbyte(0xa3)==level,'Wrong level selected')
 frames(120)
 local name=string.format('%03d',level)..'-live'
 dump(name..'.cpu',memory.readbyte,65536)
 dump(name..'.ppu',ppu.readbyte,16384)
 gui.savescreenshotas(root..name..'.png')
 local f=assert(io.open(root..'progress.txt','w'));f:write(tostring(level));f:close()
end
local f=assert(io.open(root..'done.txt','w'));f:write('101');f:close()
emu.pause()
