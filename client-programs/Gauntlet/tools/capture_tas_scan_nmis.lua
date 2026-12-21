-- Read-only timing capture: NMIs before/during the original actor scan.
local root=debug.getinfo(1,'S').source:sub(2):gsub('\\','/'):match('^(.*)/[^/]+$')..'/../build/tas/'
emu.speedmode('maximum')
assert(movie.play(root..'reference.fm2',true),'Movie load failed')
local output=os.getenv('GAUNTLET_CAPTURE_OUTPUT') or root..'scan-nmis/'
local f=assert(io.open(output..'events.jsonl','w'))
local tick,stage,actions=-1,3,0
local active,head=false,0
local interrupted_pc=0
-- Count head writes rather than subtracting wrapped pointers: player/world
-- redraws can keep enqueueing after an NMI, before the actor-scan breakpoint.
local queued,pending,last_head=0,{},memory.readbyte(0x6e)
memory.registerwrite(0x6e,1,function(a,size,value)
 queued=queued+(value-last_head)%16;last_head=value
end)
local function emit(e,deferred)
 f:write(string.format('{"tick":%d,"frame":%d,"actions":%d,"stage":%d,"in_action":%s,"enqueued":%d,"interrupted_pc":%d,"pre_scan_deferred":%d}\n',
  e.tick,e.frame,e.actions,e.stage,tostring(e.active),e.enqueued,e.pc,deferred))
end
local function flush(before_scan)
 for _,e in ipairs(pending) do emit(e,before_scan and queued-e.queued or 0) end
 pending={}
end
memory.registerexec(0xc16a,function()
 local sp=memory.getregister('s')
 interrupted_pc=memory.readbyte(0x100+(sp+2)%256)+256*memory.readbyte(0x100+(sp+3)%256)
end)
memory.registerexec(0xc49a,function()flush(false);tick=tick+1;stage=0;actions=0;active=false end)
memory.registerexec(0x98fd,function()flush(true);stage=1 end)
memory.registerexec(0xc4d5,function()stage=2 end)
local function action(potion)
 -- Match the supported dispatches counted by the native replay adapter.
 local slot=potion and memory.getregister('y') or memory.readbyte(0x75)
 local kind=memory.readbyte(0x400+slot)
 if stage==1 and (kind==3 or (kind>=0x12 and kind<=0x14) or kind==22 or kind==0x18 or kind==0x19 or kind==0x1a or (kind>=0x1c and kind<=0x24) or (kind>=40 and kind<=42)) then actions=actions+1;active=true;head=memory.readbyte(0x6e) end
end
memory.registerexec(0x8fc0,function()action(false)end);memory.registerexec(0x9aab,function()action(false)end);memory.registerexec(0x9a15,function()action(true)end)
memory.registerexec(0x9983,function()active=false end)
-- Potion dispatch saves NEXT in $75, and returns through a separate loop.
memory.registerexec(0x99ea,function()active=false end)
memory.registerexec(0x8172,function()
 if tick>=0 and stage<2 and memory.readbyte(0x8172)==0xa5 and memory.readbyte(0x8173)==9 then
  local e={tick=tick,frame=emu.framecount(),actions=actions,stage=stage,active=active,
   enqueued=(memory.readbyte(0x6e)-head)%16,pc=interrupted_pc,queued=queued}
  if stage==0 then table.insert(pending,e) else emit(e,0) end
 end
end)
for frame=1,movie.length() do emu.frameadvance()end
flush(false);f:close()
f=assert(io.open(output..'coverage.json','w'));f:write(string.format('{"through_tick":%d}\n',tick));f:close()
f=assert(io.open(output..'done.txt','w'));f:write('Scan NMI capture complete');f:close();emu.pause()



