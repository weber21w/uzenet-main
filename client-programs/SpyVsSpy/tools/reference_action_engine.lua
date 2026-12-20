-- Included by capture_reference.py --action-engine. Verification fixtures only.
local player_file=assert(io.open(root..'action-engine.bin','wb'))
player_file:write('SPYENG01')
local player_pending={}
local player_counts={}
local player_epoch=0
local player_written=0
local player_filtered=0
local player_io_epoch=0
local player_filtered_io=0
local player_entries=PLAYER_ENTRIES_LITERAL
local function wpack(value,n)
 local bytes={}
 for i=1,n do bytes[i]=string.char(value%256);value=math.floor(value/256) end
 return table.concat(bytes)
end
local function player_event(pc)
 if pc==0x8066 then player_epoch=player_epoch+1 end
 if pc==0xd159 or pc==0xd1c8 or pc==0xd1ec or pc==0xd210 then player_io_epoch=player_io_epoch+1 end
 local s=memory.getregister('s')
 for source,p in pairs(player_pending) do
  if p.target==pc and (p.stack+2)%256==s then
   if p.epoch==player_epoch and p.io_epoch==player_io_epoch then
    player_file:write(wpack(source,2)..string.char(p.actor)..string.char(p.argument)..wpack(p.frame,4)..wpack(p.cycles,4)..
     wpack(pc,2)..string.char(memory.getregister('a'))..p.before..memory.readbyterange(0,2048))
    player_written=player_written+1
   elseif p.epoch~=player_epoch then player_filtered=player_filtered+1
   else player_filtered_io=player_filtered_io+1 end
   player_pending[source]=nil
  end
 end
 if player_entries[pc] then
  local count=(player_counts[pc] or 0)+1
  player_counts[pc]=count
  local low=memory.readbyte(0x100+(s+1)%256)
  local high=memory.readbyte(0x100+(s+2)%256)
  local target=(high*256+low+1)%65536
  -- Several helpers are also entered by fallthrough. Capture only actual
  -- JSR boundaries here; their containing pair calls cover fallthrough.
  local jsr=memory.readbyte((target-3)%65536)==0x20 and
   memory.readbyte((target-2)%65536)+256*memory.readbyte((target-1)%65536)==pc
  if jsr and (count<=2 or count%5==0) then
   player_pending[pc]={stack=s,target=(high*256+low+1)%65536,actor=memory.getregister('x'),argument=memory.getregister('a'),
    frame=emu.framecount(),cycles=debugger.getcyclescount(),epoch=player_epoch,io_epoch=player_io_epoch,before=memory.readbyterange(0,2048)}
  end
 end
end
local function player_close()
 player_file:close()
 local f=assert(io.open(root..'action-engine-counts.txt','w'))
 f:write(string.format('written %d\nfiltered_nmi %d\nfiltered_io %d\n',player_written,player_filtered,player_filtered_io))
 for pc,count in pairs(player_counts) do f:write(string.format('%04X %d\n',pc,count)) end
 f:close()
end
