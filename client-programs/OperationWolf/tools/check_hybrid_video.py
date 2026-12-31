"""Actual AVR DAC/timing oracle for 144 bitmap lines plus 23 tile-HUD lines.

Frozen scenes isolate rendering. They are not gameplay or speed measurements.
"""
import hashlib,json
from PIL import Image
from check import Emulator,OUT,skip_presentation,start_local
from check_campaign_avr import put

def main():
 e=Emulator(OUT/'hybrid-video');a=e.api
 try:
  a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
  start_local(e,3);skip_presentation(e)
  e.write('wolf_test_inputs',[120,72,0,0,160,72,0,0]);a.frames(16)
  p=e.sym['WolfGameSample'];a.command('STEP_INTO');a.command(f'RUN_TO {p//2}');a.wait();a.command('STEP_OUT');a.wait()
  put(e,0x40,[0]);put(e,0x1f4,[1]);put(e,0x200,[192]*64)
  put(e,0x105,[13]);put(e,0x190,[0x56,0x34,0x12]);put(e,0x116,[0x19]);put(e,0x118,[3,4])
  from check_game import Game
  put(e,Game.damage.offset,[13,21]);put(e,Game.second_weapon.offset,[0x07,6,1])
  e.write('wolf_test_inputs',[120,72,0,0,160,72,0,0]);a.frames(24)
  font=(OUT/'hud_tiles.bin').read_bytes();assert len(font)==51*64
  from source_game import SourceGame
  from extract_assets import rgb332
  source=SourceGame().sms.render()
  for code,x in ((45,56),(47,24),(49,88)):
   native=bytes(rgb332(source.getpixel((x+xx,160+yy))) for yy in range(16) for xx in range(8))
   assert font[code*64:(code+2)*64]==native,('Original 8x16 icon',code)
   assert native[-8:]==bytes(8),'Trimmed icon row is black'
  a.command('VIDEO_BEAM ENABLE')
  # Empty UART rings can have nonzero indices after earlier traffic. The
  # ISR must restore r1 before the bitmap cursor and ROM-HUD pointer math.
  e.write('uart_tx_head',17);e.write('uart_tx_tail',17)
  def go(n):a.command('STEP_INTO');a.command(f'RUN_TO {e.sym[n]//2}');a.wait();return a.command('VIDEO_BEAM READ')
  entry=go('WolfVideo');page=e.read('wolf_hud_front');tiles=a.memory('SRAM',e.sym['wolf_hud1' if page else 'wolf_hud0'],84)
  assert list(tiles[3:12])==[40]*4+[39]+[37]*4,('P1 straight life bar',list(tiles[3:12]))
  assert list(tiles[17:26])==[44]*2+[41]*7,'Independent P2 life bar on same row'
  assert list(tiles[71:73])==[1,8] and tiles[75]==7 and tiles[78]==2,'P2 resources'
  assert list(tiles[57:59])==[2,10] and tiles[61]==4 and tiles[64]==5,'P1 resources'
  for col in (0,14):
   assert [tiles[28+col],tiles[56+col],tiles[32+col],tiles[60+col],tiles[35+col],tiles[63+col]]==[45,46,47,48,49,50]
  assert all(not any(font[c*64+56:c*64+64]) for c in tiles[56:84]),'Omitted HUD row is black'
  assert list(tiles[40:42])==[23,2],'Mission number fits the visible HUD'
  assert list(tiles[38:40])==[29,3] and list(tiles[52:54])==[29,3],'Both S2 aim speed indicators'
  assert all(not any(tiles[row*28+26:row*28+28]) for row in range(3)),'HUD content fits inside the playfield width'
  assert all(c not in (18,32) for c in tiles),'Enemy H/V labels removed'
  assert [i for i,c in enumerate(tiles) if c==29]==[38,52],'S labels are sensitivity only, not enemy counters'
  score=[11+ord(c)-ord('A') for c in 'SCORE']
  assert not any(list(tiles[i:i+5])==score for i in range(80)),'Score hidden during combat'
  frame=a.memory('SPIRAM',e.read('video_bank')<<16,57344);camera=e.read('video_xbyte')
  palette=a.memory('SRAM',e.sym['wolf_palette'],256);overlay=a.memory('SRAM',e.sym['wolf_overlay'],128);ys=a.memory('SRAM',e.sym['wolf_cursor_y'],2)
  starts=[];output=[]
  for physical in range(144):
   beam=go('wolf_line_end');row=8+physical//2;packed=frame[(row<<9)+camera:(row<<9)+camera+64]
   mask=sum((16<<(p*2) if abs(row-ys[p])<=3 else 0)|(32<<(p*2) if row==ys[p] else 0) for p in range(2))
   colors=[palette[((b>>shift)&15)|(overlay[i*2+(shift==0)]&mask)] for i,b in enumerate(packed) for shift in (4,0)]
   expected=[c for i,c in enumerate(colors) for _ in range(6 if i==127 else 11)]
   assert beam['pixels'][304:304+len(expected)]==expected,('Bitmap DAC',physical)
   starts.append(beam['line_start_abs']);output.append([c for c in colors for _ in range(11)]+[0]*76)
  periods=(7,7,6,7,7,6,6,7)
  for y in range(23):
   beam=go('wolf_hud_line_end');colors=[]
   for code in tiles[(y//8)*28:(y//8)*28+26]:
    colors.extend(font[code*64+(y&7)*8:code*64+(y&7)*8+8])
   expected=[v for x,v in enumerate(colors) for _ in range(periods[x&7])]+[0]
   actual=beam['pixels'][320:320+len(expected)]
   if actual!=expected:
    (OUT/'hud-dac-failure.json').write_text(json.dumps({'y':y,'tiles':list(tiles),'actual':actual,'expected':expected,'beam':beam}))
   assert actual==expected,('HUD DAC',y,[(i,x,v) for i,(x,v) in enumerate(zip(actual,expected)) if x!=v][:30])
   starts.append(beam['line_start_abs']);output.append([0]*16+expected[:-1]+[0]*90)
  assert starts[0]-entry['line_start_abs']==1820
  assert {b-a for a,b in zip(starts,starts[1:])}=={1820},'Scanline phase drift'
  finish=go('WolfFinish');assert finish['line_start_abs']-starts[-1]==1820,'Final HUD HSYNC'
  image=Image.new('RGB',(1484,167));image.putdata([((c&7)*255//7,((c>>3)&7)*255//7,((c>>6)&3)*85) for row in output for c in row]);image.resize((270,167)).save(OUT/'hybrid-dac.png')
  a.screenshot(e.folder/'game.png')
  # Pause keeps the combat pixels and top life row while replacing the
  # resource area. Results and score now belong to presentation cards.
  put(e,8,[1]);a.frames(24)
  go('WolfVideo');page=e.read('wolf_hud_front');result=a.memory('SRAM',e.sym['wolf_hud1' if page else 'wolf_hud0'],84)
  assert list(result[38:44])==[11+ord(c)-ord('A') for c in 'PAUSED'],'Pause caption'
  assert result[:28]==tiles[:28],'Pause preserves both life bars'
  assert all(not any(font[c*64+56:c*64+64]) for c in result[56:84]),'Omitted result row is black'
  assert not e.read('video_misses') and not e.read('wolf_lost_inputs')
  report={'status':'passed','uze_sha256':hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest(),'scope':'Frozen DAC and HUD fixtures, not gameplay','nonzero_uart_ring_indices':True,
   'bitmap_rows':72,'bitmap_physical_lines':144,'hud_physical_lines':23,'hud_tiles':[26,3],'tilemap_stride':28,'total_physical_lines':167,'scanline_clocks':1820,'bitmap_first_pixel':304,'hud_first_pixel':320,'hud_pixel_clocks':list(periods),'separate_resources':True,'both_life_bars_on_same_row':True,'score_only_on_result':True,'original_8x16_resource_icons':True,'omitted_last_row_black':True,'enemy_counters_hidden':True}
  (OUT/'hybrid-video-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
 finally:e.close()
if __name__=='__main__':main()
