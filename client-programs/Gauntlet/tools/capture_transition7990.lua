local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/transition7990/'
emu.speedmode('maximum');assert(movie.play(root..'../tas/reference.fm2',true))
for i=1,11640 do
 emu.frameadvance()
 if i==11501 or i==11502 then
  gui.savescreenshotas(root..i..'.png')
  local f=assert(io.open(root..i..'.cpu','wb'));for a=0,65535 do f:write(string.char(memory.readbyte(a)))end;f:close()
 end
end
local f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
