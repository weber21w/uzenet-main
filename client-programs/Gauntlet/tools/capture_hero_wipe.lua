local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/hero-wipe/'
local function frames(n,k) for i=1,n do joypad.set(1,k or {});emu.frameadvance() end end
emu.speedmode('maximum');frames(240);frames(20,{start=true});frames(180);frames(20,{start=true});frames(180);frames(20,{A=true});frames(180);frames(20,{right=true});frames(60)
for i=1,70 do
 joypad.set(1,i<21 and {left=true} or {})
 gui.savescreenshotas(root..string.format('%03d.png',i));emu.frameadvance()
end
local f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
