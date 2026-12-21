-- Identify gameplay sound commands and player animation states in the ROM.
local source=debug.getinfo(1,'S').source:sub(2):gsub('\\','/')
local root=source:match('^(.*)/[^/]+$')..'/../build/av/'
local log=assert(io.open(root..'events.txt','w'))
local frame=0
memory.registerexec(0xc248,function() log:write(frame..' sound '..memory.getregister('a')..'\n');log:flush() end)
local function frames(n,keys)
 for i=1,n do
  joypad.set(1,keys or {});emu.frameadvance();frame=frame+1
  if frame>1080 then log:write(frame..' pose '..memory.readbyte(0x11)..' '..memory.readbyte(0x1f)..' '..memory.readbyte(0x201)..'\n') end
 end
end
emu.speedmode('maximum')
frames(240);frames(20,{start=true});frames(180);frames(20,{start=true});frames(180)
frames(20,{A=true});frames(180);frames(20,{right=true});frames(30);frames(20,{A=true});frames(180)
frames(60,{left=true});frames(60,{A=true});frames(120)
log:close()
local f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
