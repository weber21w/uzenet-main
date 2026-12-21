local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/move5576/'
emu.speedmode('maximum');assert(movie.play(root..'../tas/reference.fm2',true))
local tick=-1
local f=assert(io.open(root..'trace.jsonl','w'))
memory.registerexec(0xc49a,function()tick=tick+1 end)
for _,pc in ipairs({0x81d6,0x82c6,0x8723,0x8728,0x8b47,0x8be7,0x8c30,0x8cd9,0x85fd}) do
 memory.registerexec(pc,function()
  if tick==5575 then
   f:write(string.format('{"pc":%d,"a":%d,"x":%d,"y":%d,"direction":%d,"clearance":%d,"actor_clearance":%d,"terrain_clearance":%d,"actor":%d,"object":%d}\n',pc,memory.getregister('a'),memory.getregister('x'),memory.getregister('y'),memory.readbyte(0x81),memory.readbyte(0x82),memory.readbyte(0x83),memory.readbyte(0x84),memory.readbyte(0x77),memory.readbyte(0x78)))
   local d=assert(io.open(root..string.format('probe-%04x.cpu',pc),'wb'));for i=0,65535 do d:write(string.char(memory.readbyte(i)))end;d:close()
  end
 end)
end
memory.registerwrite(0xac,1,function(a,size,v)
 if tick==5575 then
  local pc=memory.getregister('pc')
  f:write(string.format('{"write":%d,"value":%d,"pc":%d}\n',a,v,pc))
  local d=assert(io.open(root..string.format('writer-%04x.cpu',pc),'wb'));for i=0,65535 do d:write(string.char(memory.readbyte(i)))end;d:close()
 end
end)
while tick<5578 do emu.frameadvance()end
f:close();f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
