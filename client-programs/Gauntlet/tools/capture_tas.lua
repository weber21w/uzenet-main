-- Unmodified movie playback: snapshot immediately before each player update.
local source=debug.getinfo(1,'S').source:sub(2):gsub('\\','/')
local root=source:match('^(.*)/[^/]+$')..'/../build/tas/'
local function capture()
 emu.speedmode('maximum')
 assert(movie.play(root..'reference.fm2',true),'Movie failed to load')
 local trace=assert(io.open(root..'reference.jsonl','w'))
 local ram=assert(io.open(root..'reference.ram','wb'))
 local count=0
 memory.registerexec(0xc49a,function()
  local r=memory.readbyte
  trace:write(string.format('{"frame":%d,"tick":%d,"level":%d,"hero":%d,"x":%g,"y":%g,"health":%d,"input":%d}\n',emu.framecount(),count,r(0xa3),r(0xa6),r(0x480)*2+r(0x23)/128,r(0x500)*2+r(0x21)/128,r(0xb2)+256*r(0xb4),r(0x9d)))
  for a=0,2047 do ram:write(string.char(r(a))) end
  count=count+1
 end)
 local limit=6000
 local f=io.open(root..'frames.txt','r');if f then limit=tonumber(f:read('*a'));f:close() end
 for i=1,math.min(limit,movie.length()) do emu.frameadvance() end
 memory.registerexec(0xc49a,nil)
 trace:close();ram:close()
 gui.savescreenshotas(root..'last.png');emu.frameadvance()
 return tostring(count)..' gameplay updates captured'
end
local result=capture()
local done=assert(io.open(root..'done.txt','w'));done:write(result);done:close()
emu.pause()
