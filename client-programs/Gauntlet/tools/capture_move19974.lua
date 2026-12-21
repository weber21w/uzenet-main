local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/move19974/reference/'
assert(movie.play(root..'../../tas/reference.fm2',true));emu.speedmode('maximum')
local tick=-1
local f=assert(io.open(root..'events.jsonl','w'))
local function capture(pc,address,value)
 if tick<19971 or tick>19975 then return end
 local r=memory.readbyte
 f:write(string.format('{"tick":%d,"pc":%d,"address":%d,"value":%d,"slot":%d,"head":%d,"tail":%d,"column":%d,"left":%d,"camera_x":%d,"camera_y":%d}\n',tick,pc,address or -1,value or -1,r(0x75),r(0x6e),r(0x6f),r(0x85),r(0x86),r(0x5f),r(0x61)))
 if pc==0x98fd or pc==0xc49a then
  local d=assert(io.open(root..string.format('probe-%d-%04x.cpu',tick,pc),'wb'));for a=0,65535 do d:write(string.char(r(a)))end;d:close()
 end
end
memory.registerexec(0xc49a,function()tick=tick+1;capture(0xc49a)end)
for _,pc in ipairs({0x98fd,0x8fc0,0x95b4,0xc4d5}) do memory.registerexec(pc,function()capture(pc)end)end
for _,a in ipairs({0x6e,0x6f}) do memory.registerwrite(a,1,function(address,size,value)capture(memory.getregister('pc'),address,value)end)end
while tick<19976 do emu.frameadvance()end
f:close();f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
