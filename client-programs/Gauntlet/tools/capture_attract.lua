local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/attract/'
local f=assert(io.open(root..'inputs.jsonl','w'));local started=false
local function dump(name)
 for _,kind in ipairs({'cpu','ppu'}) do local h=assert(io.open(root..name..'.'..kind,'wb'));local read=kind=='cpu' and memory.readbyte or ppu.readbyte;for a=0,(kind=='cpu' and 65535 or 16383) do h:write(string.char(read(a))) end;h:close() end
 gui.savescreenshotas(root..name..'.png')
end
memory.registerexec(0xc49a,function()
 if not started then dump('start');started=true end
 f:write(string.format('{"frame":%d,"level":%d,"hero":%d,"input":%d}\n',emu.framecount(),memory.readbyte(0xa3),memory.readbyte(0xa6),memory.readbyte(0x9d)))
end)
emu.speedmode('maximum');for i=1,6000 do joypad.set(1,{});emu.frameadvance() end
f:close();dump('end');local h=assert(io.open(root..'done.txt','w'));h:write('complete');h:close();emu.pause()
