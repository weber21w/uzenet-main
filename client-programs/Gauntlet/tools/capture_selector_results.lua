local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/selector-results4631/'
emu.speedmode('maximum');assert(movie.play(root..'../tas/reference.fm2',true))
local tick=-1
memory.registerexec(0xc49a,function()tick=tick+1 end)
local f=assert(io.open(root..'writes.jsonl','w'))
memory.registerwrite(0xc8,32,function(a,size,v)
 if tick>=2871 and tick<2873 then
 local pc=memory.getregister('pc')
 f:write(string.format('{"address":%d,"value":%d,"pc":%d,"x":%d,"frame":%d}\n',a,v,pc,memory.getregister('x'),emu.framecount()))
 local d=assert(io.open(root..string.format('writer-%04x.cpu',pc),'wb'));for i=0,65535 do d:write(string.char(memory.readbyte(i)))end;d:close()
 end
end)
while tick<2873 do emu.frameadvance()end
f:close();f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
