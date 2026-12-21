-- Read-only movie playback; log every write to the generator phase counter.
local base=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/tas/'
local root=base..'transition-phase/'
local limit=47340
local delay=nil
local settings=io.open(base..'transition-phase-settings.txt','r')
if settings then
 root=base..settings:read('*l')..'/'
 limit=tonumber(settings:read('*l'))
 delay=tonumber(settings:read('*l'))
 settings:close()
end
local function capture()
 emu.speedmode('maximum')
 assert(movie.play(base..'reference.fm2',true),'Movie failed to load')
 local log=assert(io.open(root..'events.jsonl','w'))
 local r=memory.readbyte
 -- Optional controlled experiment: replace only the first route's sampled
 -- press/release. Zero rejects this poll; A accepts it after delay frames.
 -- The reference movie and baseline capture are never modified.
 local polls=0;local first_poll_frame=nil;local last_poll_frame=nil
 if delay then
  memory.registerexec(0x8ba8,function()
   if r(0x8002)==3 and r(0xc2)==4 and r(0xa3)==0 then
    polls=polls+1
    local frame=emu.framecount();first_poll_frame=first_poll_frame or frame
    if frame~=last_poll_frame then
     log:write(string.format('{"event":"injected_press","frame":%d,"poll":%d,"delay":%d}\n',frame,polls,delay));last_poll_frame=frame
    end
    memory.writebyte(0x9d,frame>=first_poll_frame+delay and 128 or 0);memory.writebyte(0x9e,0)
   end
  end)
  memory.registerexec(0x8bb9,function()
   if r(0x8002)==3 and r(0xc2)==4 and r(0xa3)==0 then
    memory.writebyte(0x9d,0);memory.writebyte(0x9e,0)
   end
  end)
 end
 local captured={}
 memory.registerwrite(5,1,function(address,size,value)
  local pc=memory.getregister('pc')
  log:write(string.format('{"event":"write","frame":%d,"pc":%d,"value":%d,"level":%d,"mode":%d,"pad":%d}\n',emu.framecount(),pc,value,r(0xa3),r(0xc2),r(0x9d)))
  if not captured[pc] then
   captured[pc]=true
   local f=assert(io.open(root..string.format('writer-%04x.cpu',pc),'wb'))
   for a=0,65535 do f:write(string.char(r(a))) end
   f:close()
  end
 end)
 memory.registerexec(0xc49a,function()
  log:write(string.format('{"event":"update","frame":%d,"phase":%d,"level":%d}\n',emu.framecount(),r(5),r(0xa3)))
 end)
 for i=1,math.min(limit,movie.length()) do emu.frameadvance() end
 memory.registerwrite(5,1,nil);memory.registerexec(0xc49a,nil)
 if delay then memory.registerexec(0x8ba8,nil);memory.registerexec(0x8bb9,nil) end
 log:close()
 local f=assert(io.open(root..'final.cpu','wb'))
 for a=0,65535 do f:write(string.char(r(a))) end
 f:close()
 return 'complete'
end
local result=capture()
local f=assert(io.open(root..'done.txt','w'));f:write(result);f:close()
emu.pause()
