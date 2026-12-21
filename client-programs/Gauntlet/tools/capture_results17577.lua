local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/results17577/'
assert(movie.play(root..'../tas/reference.fm2',true));emu.speedmode('maximum')
local tick=-1
local f=assert(io.open(root..'events.jsonl','w'))
local r=memory.readbyte
local function capture(pc)
 if tick~=17576 then return end
 f:write(string.format('{"pc":%d,"frame":%d,"phase":%d,"clock":%d,"pad":%d,"x":%d,"mode":%d,"queue":[%d,%d],"rank":%d}\n',pc,emu.framecount(),r(5)+256*r(6),r(9),r(0x9d),memory.getregister('x'),r(0xc2),r(0x6e),r(0x6f),r(0x18b)))
 if pc==0x887e then
  local d=assert(io.open(root..string.format('probe-%04x.cpu',pc),'wb'));for a=0,65535 do d:write(string.char(r(a)))end;d:close()
 end
end
for _,pc in ipairs({0x8773,0x87e3,0x87ee,0x884d,0x8858,0x8863,0x887e,0x88c8,0x8651,0x8660,0xc665,0xc69d,0xc353,0xc4d5}) do memory.registerexec(pc,function()capture(pc)end) end
memory.registerexec(0xc49a,function()
 tick=tick+1
 if tick%2000==0 then local p=assert(io.open(root..'progress.txt','w'));p:write(tostring(tick));p:close()end
end)
while tick<17578 do
 emu.frameadvance()
 if emu.framecount()%1000==0 then local p=assert(io.open(root..'frames.txt','w'));p:write(tostring(emu.framecount()));p:close()end
end
f:close();f=assert(io.open(root..'done.txt','w'));f:write('complete');f:close();emu.pause()
