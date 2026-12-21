-- Read-only health/clock ordering across the later treasure-results exit.
local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/results19279/reference/'
assert(movie.play(root..'../../tas/reference.fm2',true));emu.speedmode('maximum')
local tick=-1
local r=memory.readbyte
local f=assert(io.open(root..'events.jsonl','w'))
local function capture(pc,address,value)
 if tick~=19278 and tick~=17576 then return end
 f:write(string.format('{"tick":%d,"frame":%d,"pc":%d,"address":%d,"value":%d,"health":%d,"clock":%d,"phase":%d,"mode":%d,"flags":%d}\n',tick,emu.framecount(),pc,address or -1,value or -1,r(0xb2)+256*r(0xb4),r(9),r(5)+256*r(6),r(0xc2),r(0xa6)))
 if pc==0x9835 or pc==0x875f then
  local d=assert(io.open(root..string.format('probe-%d-%04x.cpu',tick,pc),'wb'));for a=0,65535 do d:write(string.char(r(a)))end;d:close()
 end
end
memory.registerexec(0xc49a,function()tick=tick+1;capture(0xc49a)end)
for _,pc in ipairs({0xc4d5,0x9835,0x86bb,0x875f,0x876e,0x8651,0xc665,0xc69d}) do memory.registerexec(pc,function()capture(pc)end)end
for _,a in ipairs({9,0xb2,0xb4}) do memory.registerwrite(a,1,function(address,size,value)capture(memory.getregister('pc'),address,value)end)end
while tick<19280 do emu.frameadvance()end
f:close();f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
