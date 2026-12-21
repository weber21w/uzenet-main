local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/move17547/selector/'
emu.speedmode('maximum');assert(movie.play(root..'../../tas/reference.fm2',true))
local tick=-1
local f=assert(io.open(root..'loader.jsonl','w'))
memory.registerexec(0xc49a,function()tick=tick+1 end)
for _,pc in ipairs({0x83bd,0x83d1,0xc489,0xc749}) do
 memory.registerexec(pc,function()
  if tick>=17409 and tick<=17410 then
   f:write(string.format('{"pc":%d,"a":%d,"x":%d,"y":%d,"direction":%d,"clearance":%d,"actor_clearance":%d,"terrain_clearance":%d,"actor":%d,"object":%d}\n',pc,memory.getregister('a'),memory.getregister('x'),memory.getregister('y'),memory.readbyte(0x81),memory.readbyte(0x82),memory.readbyte(0x83),memory.readbyte(0x84),memory.readbyte(0x77),memory.readbyte(0x78)))
   local d=assert(io.open(root..string.format('probe-%04x.cpu',pc),'wb'));for i=0,65535 do d:write(string.char(memory.readbyte(i)))end;d:close()
  end
 end)
end
memory.registerwrite(0x14,1,function(a,size,v)
 local pc=memory.getregister('pc')
 f:write(string.format('{"write14":%d,"pc":%d,"tick":%d}\n',v,pc,tick))
 local d=assert(io.open(root..string.format('writer-%04x.cpu',pc),'wb'));for i=0,65535 do d:write(string.char(memory.readbyte(i)))end;d:close()
end)
while tick<17412 do emu.frameadvance()end
f:close();f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()

