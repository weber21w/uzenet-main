-- Included by capture_reference.py --menu. Verification fixtures only.
local menu_file=assert(io.open(root..'menu.bin','wb'))
menu_file:write('SPYMNU01')
local menu_pending={}
local menu_counts={}
local menu_epoch=0
local menu_written=0
local menu_filtered=0
local menu_entries=MENU_ENTRIES_LITERAL
local function wpack(value,n)
 local bytes={}
 for i=1,n do bytes[i]=string.char(value%256);value=math.floor(value/256) end
 return table.concat(bytes)
end
local function menu_event(pc)
 if pc==0x8066 then menu_epoch=menu_epoch+1 end
 local s=memory.getregister('s')
 for source,p in pairs(menu_pending) do
  if p.target==pc and (p.stack+2)%256==s then
   if p.epoch==menu_epoch then
    menu_file:write(wpack(source,2)..string.char(p.actor,p.argument)..wpack(p.frame,4)..wpack(p.cycles,4)..
     wpack(pc,2)..string.char(memory.getregister('a'))..p.before..memory.readbyterange(0,2048))
    menu_written=menu_written+1
   else menu_filtered=menu_filtered+1 end
   menu_pending[source]=nil
  end
 end
 if menu_entries[pc] then
  local count=(menu_counts[pc] or 0)+1
  menu_counts[pc]=count
  if count<=8 or (count%257==0 and count<=3598) then
   local low=memory.readbyte(0x100+(s+1)%256)
   local high=memory.readbyte(0x100+(s+2)%256)
   menu_pending[pc]={stack=s,target=(high*256+low+1)%65536,actor=memory.getregister('x'),argument=memory.getregister((pc==0xCD33 or pc==0xCD3D) and 'a' or 'y'),
    frame=emu.framecount(),cycles=debugger.getcyclescount(),epoch=menu_epoch,before=memory.readbyterange(0,2048)}
  end
 end
end
local function menu_close()
 menu_file:close()
 local f=assert(io.open(root..'menu-counts.txt','w'))
 f:write(string.format('written %d\nfiltered_nmi %d\n',menu_written,menu_filtered))
 for pc,count in pairs(menu_counts) do f:write(string.format('%04X %d\n',pc,count)) end
 f:close()
end
