-- Independent published movie: never replace the user's FCM or its trace.
local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/tas/ending/'
emu.speedmode('maximum')
assert(movie.play(root..'../published.fm2',true),'Movie load failed')
local log=assert(io.open(root..'events.jsonl','w'))
local boss=assert(io.open(root..'boss.ram','wb'))
local bosslog=assert(io.open(root..'boss.jsonl','w'))
local last=-1;local ticks=0;local lastframe=0
memory.registerexec(0xc49a,function()
 local r=memory.readbyte;local level=r(0xa3);ticks=ticks+1;lastframe=emu.framecount()
 if level~=last then
  log:write(string.format('{"event":"level","frame":%d,"level":%d,"health":%d}\n',lastframe,level+1,r(0xb2)+256*r(0xb4)));log:flush();last=level
 end
 if level==99 then
  bosslog:write(string.format('{"frame":%d,"tick":%d,"input":%d,"x":%g,"y":%g,"health":%d}\n',lastframe,ticks,r(0x9d),r(0x480)*2+r(0x23)/128,r(0x500)*2+r(0x21)/128,r(0xb2)+256*r(0xb4)))
  for a=0,2047 do boss:write(string.char(r(a))) end
 end
end)
for i=1,movie.length()+1800 do
 if i%600==0 or i>41000 and i%120==0 then
  gui.savescreenshotas(root..string.format('frame-%05d.png',i))
 end
 emu.frameadvance()
end
memory.registerexec(0xc49a,nil)
boss:close();bosslog:close()
log:write(string.format('{"event":"end","last_gameplay_frame":%d,"updates":%d,"level":%d}\n',lastframe,ticks,last+1));log:close()
local f=assert(io.open(root..'final.cpu','wb'));for a=0,65535 do f:write(string.char(memory.readbyte(a))) end;f:close()
f=assert(io.open(root..'final.ppu','wb'));for a=0,16383 do f:write(string.char(ppu.readbyte(a))) end;f:close()
gui.savescreenshotas(root..'last.png');emu.frameadvance()
f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
