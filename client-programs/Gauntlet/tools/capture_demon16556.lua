local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/demon16556/'
emu.speedmode('maximum');assert(movie.play(root..'../tas/reference.fm2',true))
local tick=-1
local f=assert(io.open(root..'trace.jsonl','w'))
local function capture(pc)
 local slot=memory.readbyte(0x75)
 f:write(string.format('{"tick":%d,"pc":%d,"a":%d,"x":%d,"y":%d,"slot":%d,"kind":%d,"direction":%d,"clearance":%d,"actor_clearance":%d,"terrain_clearance":%d,"actor":%d,"object":%d}\n',tick,pc,memory.getregister('a'),memory.getregister('x'),memory.getregister('y'),slot,memory.readbyte(0x400+slot),memory.readbyte(0x81),memory.readbyte(0x82),memory.readbyte(0x83),memory.readbyte(0x84),memory.readbyte(0x77),memory.readbyte(0x78)))
 local d=assert(io.open(root..string.format('probe-%d-%04x-%d.cpu',tick,pc,slot),'wb'));for i=0,65535 do d:write(string.char(memory.readbyte(i)))end;d:close()
end
for _,pc in ipairs({0xb0d6,0xb140,0xb166,0xb1b3,0xabed,0x95b4,0x9702,0x95f0,0x9600,0x9610,0x8003,0x8c92,0x8330,0x8fc0,0x9aab,0x9a15,0x98fd,0x9983,0xc4d5,0x8172,0x81d6,0x8360,0x9f4e,0x9f66,0xb2c3,0x8723,0x8b47,0x8bbb}) do
 memory.registerexec(pc,function()
  if (tick>=16553 and tick<=16556) then capture(pc) end
 end)
end
memory.registerwrite(0xae,1,function(a,size,value)
 if tick>=16553 and tick<=16556 then capture(memory.getregister('pc')) end
end)
memory.registerexec(0xc49a,function()tick=tick+1;if tick>=16553 and tick<=16556 then capture(0xc49a) end end)
while tick<16558 do emu.frameadvance()end
f:close();f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()





