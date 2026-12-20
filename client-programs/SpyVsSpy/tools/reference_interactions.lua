-- Included by capture_reference.py --interactions. Verification fixtures only.
local interaction_file=assert(io.open(root..'interactions.bin','wb'))
interaction_file:write('SPYINT01')
local interaction_pending={}
local interaction_counts={}
local interaction_epoch=0
local interaction_written=0
local interaction_filtered=0
local interaction_entries=INTERACTION_ENTRIES_LITERAL
local function ipack(value,n)
 local bytes={}
 for i=1,n do bytes[i]=string.char(value%256);value=math.floor(value/256) end
 return table.concat(bytes)
end
local function interaction_event(pc)
 if pc==0x8066 then interaction_epoch=interaction_epoch+1 end
 local s=memory.getregister('s')
 for source,p in pairs(interaction_pending) do
  if p.target==pc and (p.stack+2)%256==s then
   if p.epoch==interaction_epoch then
    interaction_file:write(ipack(source,2)..string.char(p.actor)..ipack(p.frame,4)..ipack(p.cycles,4)..
     ipack(pc,2)..string.char(memory.getregister('a'))..p.before..memory.readbyterange(0,2048))
    interaction_written=interaction_written+1
   else interaction_filtered=interaction_filtered+1 end
   interaction_pending[source]=nil
  end
 end
 if interaction_entries[pc] then
  local count=(interaction_counts[pc] or 0)+1
  interaction_counts[pc]=count
  if count<=2 or count%5==0 then
   local low=memory.readbyte(0x100+(s+1)%256)
   local high=memory.readbyte(0x100+(s+2)%256)
   interaction_pending[pc]={stack=s,target=(high*256+low+1)%65536,actor=memory.getregister('x'),
    frame=emu.framecount(),cycles=debugger.getcyclescount(),epoch=interaction_epoch,before=memory.readbyterange(0,2048)}
  end
 end
end
local function interaction_close()
 interaction_file:close()
 local f=assert(io.open(root..'interaction-counts.txt','w'))
 f:write(string.format('written %d\nfiltered_nmi %d\n',interaction_written,interaction_filtered))
 for pc,count in pairs(interaction_counts) do f:write(string.format('%04X %d\n',pc,count)) end
 f:close()
end
