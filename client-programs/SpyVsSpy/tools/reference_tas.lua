-- Original FCEUX movie playback. Never substitute logical game ticks for movie
-- frames or remove lag frames. The source movie/checksum stays unchanged.
local root=ROOT_LITERAL
local source_movie=MOVIE_LITERAL
local limit=FRAME_LIMIT_LITERAL
local input_file=assert(io.open(INPUT_LITERAL,'rb'))
local input_data=input_file:read('*a');input_file:close()
assert(input_data:sub(1,8)=='SPYTAS01')
assert(movie.play(source_movie,true))
assert(movie.active() and movie.readonly())
local ram=assert(io.open(root..'/frame-ram.bin','wb'))
local polls=assert(io.open(root..'/polls.csv','w'))
local timeline=assert(io.open(root..'/frames.csv','w'))
local bit_errors=assert(io.open(root..'/bit-mismatches.csv','w'))
ram:write('SPYTAS02')
polls:write('movie_frame,cycles,pad1,pad2,nmi_counter,pad1_latch_frame,pad2_latch_frame,predicted_pad1,predicted_pad2\n')
bit_errors:write('movie_frame,cycles,pad,x,raw_a,expected_bit\n')
timeline:write('capture_index,movie_frame_before,movie_frame_after,cycles,nmi_entries,loop_entries,poll_count,lagged\n')
local nmis,loops,reads,resets=0,0,0,0
local serial_bits,serial_errors,prediction_errors=0,0,0
local function le(value)
 local out={}
 value=value%4294967296
 for i=1,4 do out[i]=string.char(value%256);value=math.floor(value/256) end
 return table.concat(out)
end
memory.registerexec(0x8000,function()resets=resets+1 end)
memory.registerexec(0x8066,function()nmis=nmis+1 end)
memory.registerexec(0x9a52,function()loops=loops+1 end)
local latch1,latch2=0,0
local prediction={0,0}
memory.registerexec(0x80b7,function()latch1=emu.framecount();prediction[1]=0 end)
memory.registerexec(0x80d9,function()latch2=emu.framecount();prediction[2]=0 end)
local function serial_bit(pad)
 local frame=emu.framecount()
 local x=memory.getregister('x')
 local actual=memory.getregister('a')
 local value=input_data:byte(12+(frame-1)*5+pad+1)
 assert(value and x>=1 and x<=8)
 local expected=math.floor(value/2^(x-1))%2
 prediction[pad]=(prediction[pad]*2+expected)%256
 serial_bits=serial_bits+1
 if actual%4~=expected then
  serial_errors=serial_errors+1
  bit_errors:write(string.format('%d,%d,%d,%d,%d,%d\n',frame,debugger.getcyclescount(),pad,x,actual,expected))
 end
end
memory.registerexec(0x80bd,function()serial_bit(1)end)
memory.registerexec(0x80df,function()serial_bit(2)end)
memory.registerexec(0x80ee,function()
 reads=reads+1
 if memory.readbyte(9)~=prediction[1] or memory.readbyte(10)~=prediction[2] then prediction_errors=prediction_errors+1 end
 polls:write(string.format('%d,%d,%d,%d,%d,%d,%d,%d,%d\n',emu.framecount(),debugger.getcyclescount(),memory.readbyte(9),memory.readbyte(10),memory.readbyte(12),latch1,latch2,prediction[1],prediction[2]))
end)
emu.speedmode('maximum')
local i=0
while i<limit do
 local before=emu.framecount()
 emu.frameadvance()
 local after=emu.framecount()
 -- The initial Lua coroutine yield may return before any emulated frame.
 -- Keep all actual frames, including lag frames, and exclude only that yield.
 if after~=before then
 assert(after==before+1)
 local cycles=debugger.getcyclescount()
 timeline:write(string.format('%d,%d,%d,%d,%d,%d,%d,%d\n',i,before,after,cycles,nmis,loops,reads,emu.lagged() and 1 or 0))
 ram:write(le(i)..le(before)..le(after)..le(cycles)..le(nmis)..le(loops)..le(reads)..memory.readbyterange(0,2048))
 if (i+1)%600==0 or i==limit-1 then
  ram:flush();polls:flush();timeline:flush()
  local progress=assert(io.open(root..'/progress','w'));progress:write(i+1);progress:close()
 end
 i=i+1
 end
end
ram:close();polls:close();timeline:close();bit_errors:close()
local state=assert(io.open(root..'/final.cpu','wb'));state:write(memory.readbyterange(0,2048));state:close()
local picture={}
for address=0,16383 do picture[#picture+1]=string.char(ppu.readbyte(address)) end
local video=assert(io.open(root..'/final.ppu','wb'));video:write(table.concat(picture));video:close()
local counts=assert(io.open(root..'/counts.txt','w'))
counts:write(string.format('frames %d\nnmis %d\nloops %d\npolls %d\nresets %d\nserial_bits %d\nserial_errors %d\nprediction_errors %d\n',limit,nmis,loops,reads,resets,serial_bits,serial_errors,prediction_errors));counts:close()
local done=assert(io.open(root..'/done','w'));done:write('ok\n');done:close()
