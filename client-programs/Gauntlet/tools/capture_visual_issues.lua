local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/visual-issues/'
local function frames(n,k) for i=1,n do joypad.set(1,k or {});emu.frameadvance() end end
local function shot(name)
 for _,kind in ipairs({'cpu','ppu'}) do
  local f=assert(io.open(root..name..'.'..kind,'wb'));local read=kind=='cpu' and memory.readbyte or ppu.readbyte
  for a=0,(kind=='cpu' and 65535 or 16383) do f:write(string.char(read(a))) end;f:close()
 end
 gui.savescreenshotas(root..name..'.png')
end
emu.speedmode('maximum');frames(240)
for i=0,31 do gui.savescreenshotas(root..string.format('title-%02d.png',i));frames(4) end
frames(20,{start=true});frames(180);frames(20,{start=true});frames(180);frames(20,{A=true});frames(180)
local menu=savestate.create();savestate.save(menu)
local requested=98;local selected=false;local loaded=false
memory.registerexec(0xc749,function() if not selected then memory.setregister('a',requested);memory.writebyte(0xa8,requested);selected=true end end)
memory.registerexec(0xc77f,function() if requested==99 then memory.setregister('pc',0xc782) end end)
memory.registerexec(0xc489,function() if selected then loaded=true end end)
for level=98,99 do
 savestate.load(menu);requested=level;selected=false;loaded=false
 frames(20,{right=true});frames(30);frames(20,{A=true})
 for i=1,1200 do if loaded then break end;frames(1) end
 assert(loaded,'Level failed to load')
 for i=0,3 do shot(string.format('level%d-%d',level+1,i));frames(30) end
 if level==99 then
  memory.writebyte(0x480,96);memory.writebyte(0x500,120)
  memory.writebyte(0x23,0);memory.writebyte(0x21,0)
  frames(90);shot('dragon');frames(2)
 end
end
local f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
