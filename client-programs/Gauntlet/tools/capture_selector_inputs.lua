-- Exercise the original loader with each numbered level and the attract-demo ID.
local source=debug.getinfo(1,'S').source:sub(2):gsub('\\','/')
local root=source:match('^(.*)/[^/]+$')..'/../build/selector-inputs/'
local function dump(name,read,count)
 local f=assert(io.open(root..name,'wb'))
 for a=0,count-1 do f:write(string.char(read(a))) end
 f:close()
end
local function frames(n,keys)
 for i=1,n do joypad.set(1,keys or {});emu.frameadvance() end
end
local function check(value,message)
 if not value then
  local f=assert(io.open(root..'done.txt','w'));f:write('ERROR: '..message);f:close()
  error(message)
 end
end
emu.speedmode('maximum')
frames(240);frames(20,{start=true});frames(180)
frames(20,{start=true});frames(180);frames(20,{A=true});frames(180)
local menu=savestate.create();savestate.save(menu)
local requested=0
local variant=0
local count,seed,salt,index=0,0,0,0
local choosing=false
local selected=false
local captured=false
memory.registerexec(0xc749,function()
 if not selected then
  memory.setregister('a',requested)
  memory.writebyte(0xa8,requested)
  selected=true
 end
end)
-- Level 100 has a combination-entry gate before the map loader. Extraction
-- skips that UI only; the original map/graphics/object decoder still runs.
memory.registerexec(0xc77f,function()
 if requested==99 then memory.setregister('pc',0xc782) end
end)
memory.registerexec(0xc489,function()
 if selected and not captured then
  local name=string.format('%03d-%02d',requested,variant)
  dump(name..'.cpu',memory.readbyte,65536)
  dump(name..'.ppu',ppu.readbyte,16384)
  captured=true
 end
end)
memory.registerexec(0x83bd,function()
 if selected and not captured and memory.readbyte(0x83bd)==0xa5 and memory.readbyte(0x83be)==0x75 then
  count=memory.readbyte(0x75);salt=memory.readbyte(0x26)
  index=memory.getregister('x');seed=memory.readbyte((0xa8+index)%256);choosing=true
 end
end)
memory.registerexec(0x83d1,function()
 if choosing and memory.readbyte(0x83d1)==0x85 and memory.readbyte(0x83d2)==0x75 then
  memory.setregister('a',variant+1);choosing=false
 end
end)
local log=assert(io.open(root..'metadata.jsonl','w'))
for _,level in ipairs({3,7,12,18,23,28,32,35,40,48,54,56,61,66,69,70,77,82,87,90,91,92,96}) do
 variant=0
 repeat
  savestate.load(menu);requested=level;selected=false;captured=false;choosing=false
  frames(20,{right=true});frames(30);frames(20,{A=true})
  for wait=1,1200 do if captured then break end;frames(1) end
  check(selected and captured,'Loader failed '..level)
  check(count>0 and count<32,'Invalid candidate count '..count)
  log:write(string.format('{"level":%d,"variant":%d,"count":%d,"seed":%d,"salt":%d,"index":%d}\n',level,variant,count,seed,salt,index));log:flush()
  local f=assert(io.open(root..'progress.txt','w'));f:write(level..' variant '..variant..' of '..count);f:close()
  variant=variant+1
 until variant>=1
end
log:close()
local f=assert(io.open(root..'done.txt','w'));f:write('Variants captured');f:close();emu.pause()
