local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/frontend/'
local log=assert(io.open(root..'sounds.txt','w'))
memory.registerexec(0xc248,function() log:write(emu.framecount()..' '..memory.getregister('a')..'\n');log:flush() end)
local function dump(name,read,count)
 local f=assert(io.open(root..name,'wb'));for a=0,count-1 do f:write(string.char(read(a))) end;f:close()
end
local function shot(name)
 dump(name..'.cpu',memory.readbyte,65536);dump(name..'.ppu',ppu.readbyte,16384);gui.savescreenshotas(root..name..'.png')
end
local function frames(n,k) for i=1,n do joypad.set(1,k or {});emu.frameadvance() end end
emu.speedmode('maximum')
frames(240);shot('title')
frames(20,{start=true});frames(180);shot('players1')
frames(1,{down=true});frames(30);shot('players2')
frames(1,{up=true});frames(30)
frames(20,{start=true});frames(180);shot('heroes')
frames(20,{A=true});frames(180)
frames(20,{right=true});frames(30);shot('elf')
local f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();log:close();emu.pause()
