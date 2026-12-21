local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/move13177/'
emu.speedmode('maximum');assert(movie.play(root..'../tas/reference.fm2',true))
local tick=-1
local f=assert(io.open(root..'trace.jsonl','w'))
memory.registerexec(0xc49a,function()tick=tick+1 end)
local function capture(pc)
 local slot=memory.readbyte(0x75)
 f:write(string.format('{"tick":%d,"pc":%d,"a":%d,"x":%d,"y":%d,"slot":%d,"kind":%d,"direction":%d,"clearance":%d,"actor_clearance":%d,"terrain_clearance":%d,"actor":%d,"object":%d}\n',tick,pc,memory.getregister('a'),memory.getregister('x'),memory.getregister('y'),slot,memory.readbyte(0x400+slot),memory.readbyte(0x81),memory.readbyte(0x82),memory.readbyte(0x83),memory.readbyte(0x84),memory.readbyte(0x77),memory.readbyte(0x78)))
 local d=assert(io.open(root..string.format('probe-%d-%04x-%d.cpu',tick,pc,slot),'wb'));for i=0,65535 do d:write(string.char(memory.readbyte(i)))end;d:close()
end
for _,pc in ipairs({0x8fc0,0x81d6,0x82c6,0x8723,0x8728,0x8b47,0x8be7,0x8c30,0x8cd9,0x85fd,0x9a15,0x98fd,0x861b}) do
 memory.registerexec(pc,function()
  if (tick>=13174 and tick<=13177) then capture(pc) end
 end)
end
memory.registerwrite(0xae,1,function(a,size,value)
 if tick>=13174 and tick<=13177 then capture(memory.getregister('pc')) end
end)
while tick<13179 do emu.frameadvance()end
f:close();f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
