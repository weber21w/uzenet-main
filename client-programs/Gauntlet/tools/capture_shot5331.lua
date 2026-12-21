local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/shot5331/'
emu.speedmode('maximum');assert(movie.play(root..'../tas/reference.fm2',true))
local tick=-1
local f=assert(io.open(root..'trace.jsonl','w'))
memory.registerexec(0xc49a,function()tick=tick+1 end)
for _,pc in ipairs({0xb135,0xb138,0xa53e,0x80b2}) do
 memory.registerexec(pc,function()
  if tick>=5329 and tick<=5331 then
   f:write(string.format('{"update":%d,"pc":%d,"a":%d,"x":%d,"y":%d,"shot":%d,"cx":%d,"cy":%d}\n',tick+1,pc,memory.getregister('a'),memory.getregister('x'),memory.getregister('y'),memory.readbyte(0x8c),memory.readbyte(0x88),memory.readbyte(0x89)))
   if tick==5330 and pc==0xb135 then
    local d=assert(io.open(root..'before.cpu','wb'));for i=0,65535 do d:write(string.char(memory.readbyte(i)))end;d:close()
   end
  end
 end)
end
while tick<5333 do emu.frameadvance()end
f:close();f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
