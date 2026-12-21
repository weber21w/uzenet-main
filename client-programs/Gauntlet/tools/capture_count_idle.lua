local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/menu-reference/'
local log=assert(io.open(root..'sounds.txt','w'))
memory.registerexec(0xc248,function() log:write(emu.framecount()..' '..memory.getregister('a')..'\n');log:flush() end)
local function frames(n,k) for i=1,n do joypad.set(1,k or {});emu.frameadvance() end end
emu.speedmode('maximum');frames(240);frames(20,{start=true})
for i=1,1800 do
 frames(1)
 if i%120==0 then gui.savescreenshotas(root..'count-'..i..'.png') end
end
frames(1,{down=true});frames(60);frames(20,{start=true});frames(120)
log:close();local f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
