local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/elf/'
local f=assert(io.open(root..'trace.txt','w'))
local function frames(n,k,log)
 for i=1,n do joypad.set(1,k or {});emu.frameadvance()
 if log then f:write(string.format('%s %d %d %d %d %d %d %d %d\n',log,memory.readbyte(0x480),memory.readbyte(0x500),memory.readbyte(0x23),memory.readbyte(0x21),memory.readbyte(0x4b),memory.readbyte(0x55),memory.readbyte(0x241),memory.readbyte(0x242))) end end
end
emu.speedmode('maximum')
frames(240);frames(20,{start=true});frames(180);frames(20,{start=true});frames(180);frames(20,{A=true});frames(180);frames(20,{right=true});frames(30);frames(20,{A=true});frames(180)
local s=savestate.create();savestate.save(s)
frames(15,{left=true},'left');savestate.load(s);frames(15,{left=true,up=true},'diag');savestate.load(s);frames(20,{A=true},'shot')
f:close();local d=io.open(root..'done.txt','w');d:write('complete');d:close();emu.pause()
