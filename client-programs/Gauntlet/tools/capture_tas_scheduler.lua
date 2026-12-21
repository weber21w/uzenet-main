-- Read-only scheduling trace. Never edits RAM, controller input, or movie.
local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/tas/'
emu.speedmode('maximum')
assert(movie.play(root..'reference.fm2',true),'Movie load failed')
local f=assert(io.open(root..'scheduler/events.jsonl','w'))
local tick=0
local function event(kind,slot)
 f:write(string.format('{"event":"%s","update":%d,"frame":%d,"slot":%d,"pending":%d,"clock":%d,"column":%d,"left":%d}\n',kind,tick,emu.framecount(),slot or memory.readbyte(0x75),(memory.readbyte(0x6e)-memory.readbyte(0x6f))%16,memory.readbyte(9),memory.readbyte(0x85),memory.readbyte(0x86)))
end
memory.registerexec(0xc49a,function()tick=tick+1;event('player')end)
memory.registerexec(0x98fd,function()event('scan')end)
memory.registerexec(0x8fc0,function()event('move')end)
memory.registerexec(0x9aab,function()event('generate')end)
memory.registerexec(0x9998,function()event('scan_end')end)
memory.registerexec(0xc4d5,function()event('actors_end')end)
-- Bank zero NMI; distinguish it from bank one's code at the same address.
memory.registerexec(0x8053,function()
 if memory.readbyte(0x8053)==0xa6 and memory.readbyte(0x8054)==0x6f then event('drain_start')end
end)
memory.registerexec(0x80e1,function()
 if memory.readbyte(0x80e1)==0x20 and memory.readbyte(0x80e2)==0x79 then event('drain_end')end
end)
for i=1,movie.length() do emu.frameadvance();if tick>=600 then break end end
f:close()
f=assert(io.open(root..'scheduler/done.txt','w'));f:write('Scheduler capture complete');f:close();emu.pause()
