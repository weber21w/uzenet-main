local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/ghost3845/'
emu.speedmode('maximum');assert(movie.play(root..'../tas/reference.fm2',true))
local tick=-1
memory.registerexec(0xc49a,function()tick=tick+1; if tick==3836 then local d=assert(io.open(root..'before.cpu','wb'));for i=0,65535 do d:write(string.char(memory.readbyte(i)))end;d:close() end end)
local f=assert(io.open(root..'writes.jsonl','w'))
for _,pc in ipairs({0xb135,0xb138}) do
 memory.registerexec(pc,function()
  if tick>=3831 and tick<=3845 then f:write(string.format('{"event":"shot","tick":%d,"pc":%d,"index":%d,"px":%d,"py":%d,"a":%d,"y":%d}\n',tick,pc,memory.readbyte(0x8c),memory.readbyte(0x88),memory.readbyte(0x89),memory.getregister('a'),memory.getregister('y'))) end
 end)
end
memory.registerwrite(0x2f,20,function(a,size,v)
 if tick>=3831 and tick<=3845 then
  f:write(string.format('{"event":"projectile_write","tick":%d,"address":%d,"value":%d,"pc":%d}\n',tick,a,v,memory.getregister('pc')))
 end
end)
while tick<3846 do emu.frameadvance()end
f:close();f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
