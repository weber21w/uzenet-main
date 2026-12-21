-- Reference extraction only: runs the supplied NES ROM in FCEUX.
local source=debug.getinfo(1,'S').source:sub(2):gsub('\\','/')
local root=source:match('^(.*)/[^/]+$')..'/../build/reference/'
local function dump(name,read,start,count)
 local f=assert(io.open(root..name,'wb'))
 for a=start,start+count-1 do f:write(string.char(read(a))) end
 f:close()
end
local function snapshot(name)
 dump(name..'.cpu',memory.readbyte,0,65536)
 dump(name..'.ppu',ppu.readbyte,0,16384)
 gui.savescreenshotas(root..name..'.png')
end
local function frames(n,keys)
 for i=1,n do joypad.set(1,keys or {});emu.frameadvance() end
end
emu.speedmode('maximum')
frames(240);snapshot('title')
frames(20,{start=true});frames(180);snapshot('start1')
frames(20,{start=true});frames(180);snapshot('start2')
frames(20,{A=true});frames(180);snapshot('start3')
frames(20,{right=true});frames(30);frames(20,{A=true});frames(180);snapshot('start4')
local f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close()
emu.pause()
