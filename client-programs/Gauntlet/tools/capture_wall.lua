local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/wall-reference/'
local function frames(n,k) for i=1,n do joypad.set(1,k or {});emu.frameadvance() end end
local function shot(name)
 for _,kind in ipairs({'cpu','ppu'}) do
  local f=assert(io.open(root..name..'.'..kind,'wb'));local read=kind=='cpu' and memory.readbyte or ppu.readbyte
  for a=0,(kind=='cpu' and 65535 or 16383) do f:write(string.char(read(a))) end;f:close()
 end
 gui.savescreenshotas(root..name..'.png')
end
emu.speedmode('maximum');frames(240);frames(20,{start=true});frames(180)
frames(20,{start=true});frames(180);frames(20,{A=true});frames(180)
memory.registerexec(0xc749,function() memory.setregister('a',2);memory.writebyte(0xa8,2) end)
frames(20,{right=true});frames(30);frames(20,{A=true});frames(180)
memory.writebyte(0x480,48);memory.writebyte(0x500,24);frames(60);shot('before')
local log=assert(io.open(root..'writes.txt','w'));local addr=0;local high=true
memory.registerwrite(0x2006,function(a,n,v) if high then addr=v*256 else addr=addr%256+math.floor(addr/256)*256+v end;high=not high end)
memory.registerwrite(0x2007,function(a,n,v) if addr>=0x202c and addr<=0x202d then log:write(string.format('%04x %02x PC%04x\n',addr,v,memory.getregister('pc'))) end;addr=addr+1 end)
frames(60,{A=true,up=true});frames(10);shot('after')
log:close()
local f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
