-- Record clock timing without modifying the movie, RAM, or primary TAS trace.
local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/tas/'
emu.speedmode('maximum')
assert(movie.play(root..'reference.fm2',true),'Movie load failed')
local f=assert(io.open(root..'clocks/events.jsonl','w'))
local tick=-1
local function event(kind)
 f:write(string.format('{"event":"%s","tick":%d,"frame":%d,"clock":%d,"phase":%d}\n',kind,tick,emu.framecount(),memory.readbyte(9),memory.readbyte(5)))
end
memory.registerexec(0xc49a,function()tick=tick+1;event('player')end)
memory.registerexec(0x9835,function()event('health_start')end)
memory.registerexec(0x9855,function()event('health_check')end)
memory.registerexec(0x988b,function()event('health_reset')end)
memory.registerexec(0x98a1,function()event('health_end')end)
-- $8172 is the clock decrement in NMI bank zero; distinguish the bank's opcode.
memory.registerexec(0x8172,function()
 if memory.readbyte(0x8172)==0xa5 and memory.readbyte(0x8173)==9 then event('nmi')end
end)
for i=1,movie.length() do emu.frameadvance()end
memory.registerexec(0xc49a,nil);memory.registerexec(0x9835,nil);memory.registerexec(0x9855,nil);memory.registerexec(0x988b,nil);memory.registerexec(0x98a1,nil);memory.registerexec(0x8172,nil)
f:close();f=assert(io.open(root..'clocks/done.txt','w'));f:write('Clock capture complete');f:close();emu.pause()
