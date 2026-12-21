local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/routes/'
local function frames(n,k) for i=1,n do joypad.set(1,k or {});emu.frameadvance() end end
emu.speedmode('maximum');frames(240);frames(20,{start=true});frames(180)
frames(20,{start=true});frames(180);frames(20,{A=true});frames(180)
local base=savestate.create();savestate.save(base)
local requested=0;local selected=false
memory.registerexec(0xc749,function()
 if not selected then memory.setregister('a',requested);memory.writebyte(0xa8,requested);selected=true end
end)
for level=0,98 do
 savestate.load(base);requested=level;selected=false
 frames(20,{right=true});frames(30);frames(20,{A=true});frames(180)
 assert(memory.readbyte(0xa3)==level,'Wrong level')
 local destinations={}
 for i=2,127 do
  local kind=memory.readbyte(0x400+i);local state=memory.readbyte(0x580+i)
  if kind==16 then destinations[level+1]=true
  elseif kind==17 or (kind==4 and state>=128) then destinations[state%128]=true end
 end
 local game=savestate.create();savestate.save(game);frames(1)
 for next,_ in pairs(destinations) do
 savestate.load(game);frames(1)
 memory.writebyte(0xa8,next);memory.writebyte(0x0f,0x11);memory.writebyte(0x600,1)
 frames(260)
 local name=string.format('M%03d%03d',level,next)
 gui.savescreenshotas(root..name..'.png')
 frames(2)
 local f=assert(io.open(root..name..'.cpu','wb'));for a=0,65535 do f:write(string.char(memory.readbyte(a))) end;f:close()
 f=assert(io.open(root..name..'.ppu','wb'));for a=0,16383 do f:write(string.char(ppu.readbyte(a))) end;f:close()
 f=assert(io.open(root..'progress.txt','w'));f:write(name);f:close()
 end
end
local f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
