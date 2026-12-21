local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/exit2842/'
emu.speedmode('maximum');assert(movie.play(root..'../tas/reference.fm2',true))
local tick=-1
memory.registerexec(0xc49a,function()tick=tick+1 end)
local f=assert(io.open(root..'writes.jsonl','w'))
memory.registerwrite(0x400,128,function(a,size,v)
 if tick==2719 then
  f:write(string.format('{"address":%d,"value":%d,"pc":%d,"a":%d,"x":%d,"y":%d,"frame":%d}\n',a,v,memory.getregister('pc'),memory.getregister('a'),memory.getregister('x'),memory.getregister('y'),emu.framecount()))
  if v==16 then
   local d=assert(io.open(root..'exit-'..a..'.cpu','wb'))
   for i=0,65535 do d:write(string.char(memory.readbyte(i)))end;d:close()
  end
 end
end)
memory.registerexec(0x83bd,function() if tick==2719 then f:write(string.format('{\"selection\":true,\"phase\":%d,\"salt\":%d,\"count\":%d,\"x\":%d,\"level\":%d}\n',memory.readbyte(5),memory.readbyte(0x26),memory.readbyte(0x75),memory.getregister('x'),memory.readbyte(0xa8))) end end)
while tick<2720 do emu.frameadvance()end
f:close();f=assert(io.open(root..'done.txt','w'));f:write('done');f:close();emu.pause()
