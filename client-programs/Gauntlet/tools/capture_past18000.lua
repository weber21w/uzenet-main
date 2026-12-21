-- Read-only probes for the first actor and player differences after 18000.
local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/past18000/reference/'
assert(movie.play(root..'../../tas/reference.fm2',true));emu.speedmode('maximum')
local tick=-1
local f=assert(io.open(root..'events.jsonl','w'))
local r=memory.readbyte
local function capture(pc)
 if tick~=18798 and tick~=18891 then return end
 local slot=r(0x75)
 f:write(string.format('{"tick":%d,"pc":%d,"a":%d,"x":%d,"y":%d,"slot":%d,"kind":%d,"queue":[%d,%d],"direction":%d,"clearance":%d,"actor_clearance":%d,"terrain_clearance":%d,"actor":%d,"object":%d}\n',tick,pc,memory.getregister('a'),memory.getregister('x'),memory.getregister('y'),slot,r(0x400+slot),r(0x6e),r(0x6f),r(0x81),r(0x82),r(0x83),r(0x84),r(0x77),r(0x78)))
 local d=assert(io.open(root..string.format('probe-%d-%04x-%d.cpu',tick,pc,slot),'wb'));for i=0,65535 do d:write(string.char(r(i)))end;d:close()
end
memory.registerexec(0xc49a,function()tick=tick+1;capture(0xc49a)end)
for _,pc in ipairs({0x8723,0x8728,0x8b47,0x8be7,0x8c30,0x8cd9,0x98fd,0x8fc0,0x9aab,0x9a15,0x95b4,0x9b22,0xc4d5}) do
 memory.registerexec(pc,function()capture(pc)end)
end
while tick<18893 do emu.frameadvance()end
f:close();f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
