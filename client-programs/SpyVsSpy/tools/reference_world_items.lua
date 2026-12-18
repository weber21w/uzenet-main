-- Included by capture_reference.py --world-items. Verification fixtures only.
local world_file=assert(io.open(root..'world-items.bin','wb'))
world_file:write('SPYWLD01')
local world_pending={}
local world_counts={}
local world_epoch=0
local world_written=0
local world_filtered=0
local world_entries=WORLD_ENTRIES_LITERAL
local function wpack(value,n)
 local bytes={}
 for i=1,n do bytes[i]=string.char(value%256);value=math.floor(value/256) end
 return table.concat(bytes)
end
local function world_event(pc)
 if pc==0x8066 then world_epoch=world_epoch+1 end
 local s=memory.getregister('s')
 for source,p in pairs(world_pending) do
  if p.target==pc and (p.stack+2)%256==s then
   if p.epoch==world_epoch then
    world_file:write(wpack(source,2)..string.char(p.actor)..wpack(p.frame,4)..wpack(p.cycles,4)..
     wpack(pc,2)..string.char(memory.getregister('a'))..p.before..memory.readbyterange(0,2048))
    world_written=world_written+1
   else world_filtered=world_filtered+1 end
   world_pending[source]=nil
  end
 end
 if world_entries[pc] then
  local count=(world_counts[pc] or 0)+1
  world_counts[pc]=count
  if count<=2 or count%5==0 then
   local low=memory.readbyte(0x100+(s+1)%256)
   local high=memory.readbyte(0x100+(s+2)%256)
   world_pending[pc]={stack=s,target=(high*256+low+1)%65536,actor=memory.getregister('x'),
    frame=emu.framecount(),cycles=debugger.getcyclescount(),epoch=world_epoch,before=memory.readbyterange(0,2048)}
  end
 end
end
local function world_close()
 world_file:close()
 local f=assert(io.open(root..'world-item-counts.txt','w'))
 f:write(string.format('written %d\nfiltered_nmi %d\n',world_written,world_filtered))
 for pc,count in pairs(world_counts) do f:write(string.format('%04X %d\n',pc,count)) end
 f:close()
end
