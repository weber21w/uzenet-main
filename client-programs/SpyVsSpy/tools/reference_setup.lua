-- Included by capture_reference.py --setup. Verification fixtures only.
local setup_file=assert(io.open(root..'setup.bin','wb'))
setup_file:write('SPYSET01')
local setup_pending={}
local setup_counts={}
local setup_epoch=0
local setup_written=0
local setup_filtered=0
local setup_entries=SETUP_ENTRIES_LITERAL
local function wpack(value,n)
 local bytes={}
 for i=1,n do bytes[i]=string.char(value%256);value=math.floor(value/256) end
 return table.concat(bytes)
end
local function setup_event(pc)
 if pc==0x8066 then setup_epoch=setup_epoch+1 end
 local s=memory.getregister('s')
 for source,p in pairs(setup_pending) do
  if p.target==pc and (p.stack+2)%256==s then
   if p.epoch==setup_epoch then
    setup_file:write(wpack(source,2)..string.char(p.actor,p.argument)..wpack(p.frame,4)..wpack(p.cycles,4)..
     wpack(pc,2)..string.char(memory.getregister('a'))..p.before..memory.readbyterange(0,2048))
    setup_written=setup_written+1
   else setup_filtered=setup_filtered+1 end
   setup_pending[source]=nil
  end
 end
 if setup_entries[pc] then
  local count=(setup_counts[pc] or 0)+1
  setup_counts[pc]=count
  -- Keep all cells from the two intro maps, including active rectangles;
  -- pollers use sparse bounded samples so captures remain compact.
  if (pc==0xDB92 and count<=70) or count<=8 or (count%257==0 and count<=3598) then
   local low=memory.readbyte(0x100+(s+1)%256)
   local high=memory.readbyte(0x100+(s+2)%256)
   setup_pending[pc]={stack=s,target=(high*256+low+1)%65536,actor=memory.getregister('x'),argument=memory.getregister('y'),
    frame=emu.framecount(),cycles=debugger.getcyclescount(),epoch=setup_epoch,before=memory.readbyterange(0,2048)}
  end
 end
end
local function setup_close()
 setup_file:close()
 local f=assert(io.open(root..'setup-counts.txt','w'))
 f:write(string.format('written %d\nfiltered_nmi %d\n',setup_written,setup_filtered))
 for pc,count in pairs(setup_counts) do f:write(string.format('%04X %d\n',pc,count)) end
 f:close()
end
