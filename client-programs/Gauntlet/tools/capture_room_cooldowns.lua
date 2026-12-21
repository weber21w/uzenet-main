-- Observe every room load in the TAS; never alter the original state.
local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/room-cooldowns-reference/'
emu.speedmode('maximum');assert(movie.play(root..'../tas/reference.fm2',true))
local tick=-1
local f=assert(io.open(root..'loads.jsonl','w'))
local before=nil
local function timers()
 local t={};for i=0,127 do t[#t+1]=memory.readbyte(0x600+i)end
 return t
end
memory.registerexec(0xc49a,function()tick=tick+1 end)
memory.registerexec(0xc749,function()before=timers()end)
memory.registerexec(0xc489,function()
 if before then
  local after=timers()
  f:write(string.format('{"update":%d,"level":%d,"before":[%s],"after":[%s]}\n',tick+1,memory.readbyte(0xa3),table.concat(before,','),table.concat(after,',')))
  before=nil
 end
end)
while tick<6001 do emu.frameadvance()end
f:close();f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
