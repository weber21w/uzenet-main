local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/contact3048/'
emu.speedmode('maximum');assert(movie.play(root..'../tas/reference.fm2',true))
local tick=-1
memory.registerexec(0xc49a,function()tick=tick+1; if tick==3047 then local d=assert(io.open(root..'before.cpu','wb'));for i=0,65535 do d:write(string.char(memory.readbyte(i)))end;d:close() end end)
local f=assert(io.open(root..'writes.jsonl','w'))
for _,pc in ipairs({0x8fff,0x9011,0x90e5,0x914a}) do
 memory.registerexec(pc,function()
  if tick==3047 then f:write(string.format('{"event":"contact","pc":%d,"slot":%d,"a":%d,"x":%d,"desired":%d,"direction":%d,"player_x":%d,"player_y":%d}\n',pc,memory.readbyte(0x75),memory.getregister('a'),memory.getregister('x'),memory.readbyte(0x81),memory.readbyte(0x87),memory.readbyte(0x480)*2,memory.readbyte(0x500)*2)) end
 end)
end
memory.registerwrite(0xb2,4,function(a,size,v)
 if tick>=3040 and tick<3050 then
 local pc=memory.getregister('pc')
 f:write(string.format('{"address":%d,"value":%d,"pc":%d,"x":%d,"frame":%d}\n',a,v,pc,memory.getregister('x'),emu.framecount()))
 local d=assert(io.open(root..string.format('writer-%04x.cpu',pc),'wb'));for i=0,65535 do d:write(string.char(memory.readbyte(i)))end;d:close()
 end
end)
while tick<3050 do emu.frameadvance()end
f:close();f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
