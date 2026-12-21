local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/tas/results-inputs/'
local output=os.getenv('GAUNTLET_CAPTURE_OUTPUT') or root
assert(movie.play(root..'../reference.fm2',true));emu.speedmode('maximum')
local tick=-1
local f=assert(io.open(output..'controller.jsonl','w'))
memory.registerexec(0xc49a,function()tick=tick+1 end)
for _,pc in ipairs({0x86be,0x873e,0x8757}) do
 memory.registerexec(pc,function()
  if memory.readbyte(0xc2)~=10 or memory.readbyte(pc)~=0xa5 or memory.readbyte(pc+1)~=0x9d then return end
  f:write(string.format('{"tick":%d,"frame":%d,"pc":%d,"pad1":%d,"pad2":%d,"phase":%d}\n',tick,emu.framecount(),pc,memory.readbyte(0x9d),memory.readbyte(0x9e),memory.readbyte(5)+256*memory.readbyte(6)))
 end)
end
for frame=1,movie.length() do emu.frameadvance()end
f:close();f=assert(io.open(output..'coverage.json','w'));f:write(string.format('{"through_tick":%d}\n',tick));f:close()
f=assert(io.open(output..'done.txt','w'));f:write('complete');f:close();emu.pause()
