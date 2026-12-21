local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/presentation-reference/'
emu.speedmode('maximum')
assert(movie.play(root..'../tas/published.fm2',true))
for i=1,60000 do
 if i>=42120 and i%120==0 then gui.savescreenshotas(root..string.format('frame-%05d.png',i)) end
 emu.frameadvance()
end
local f=assert(io.open(root..'final.ppu','wb'));for a=0,16383 do f:write(string.char(ppu.readbyte(a))) end;f:close()
f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
