local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/demon5550/'
emu.speedmode('maximum');assert(movie.play(root..'../tas/reference.fm2',true))
local tick=-1
local f=assert(io.open(root..'trace.jsonl','w'))
memory.registerexec(0xc49a,function()tick=tick+1 end)
for _,pc in ipairs({0xb135,0xb138,0xa53e,0x80b2,0x9ae2,0x9b04,0x9ab5,0x9ab8}) do
 memory.registerexec(pc,function()
  if tick>=5547 and tick<=5551 then
   f:write(string.format('{"update":%d,"pc":%d,"a":%d,"x":%d,"y":%d,"shot":%d,"cx":%d,"cy":%d}\n',tick+1,pc,memory.getregister('a'),memory.getregister('x'),memory.getregister('y'),memory.readbyte(0x8c),memory.readbyte(0x88),memory.readbyte(0x89)))
   if memory.readbyte(0x73)==38 and pc==0x9ab5 then
    local d=assert(io.open(root..string.format('generator-%d.cpu',tick+1),'wb'));for i=0,65535 do d:write(string.char(memory.readbyte(i)))end;d:close()
   end
  end
 end)
end
for _,addr in ipairs({0x442,0x626}) do
 memory.registerwrite(addr,1,function(a,size,v)
 if tick>=5546 and tick<=5551 then
 f:write(string.format('{"update":%d,"write":%d,"value":%d,"pc":%d}\n',tick+1,a,v,memory.getregister('pc')))
 local d=assert(io.open(root..string.format('write-%d-%04x-%04x.cpu',tick+1,a,memory.getregister('pc')),'wb'));for i=0,65535 do d:write(string.char(memory.readbyte(i)))end;d:close()
 end
 end)
end
while tick<5553 do emu.frameadvance()end
f:close();f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
