"""Actual AVR presentation flow, native text, intro cadence and source scores.

Completed-mission fixtures exercise transitions; they are not playthroughs.
"""
import argparse,collections,hashlib,json
from pathlib import Path
from check import Emulator,OUT,ROOT,skip_presentation,start_local
from check_campaign_avr import put
from source_game import SourceGame
from check_game import Game
from graphics import active_card
STRIDE=7680

def main():
 parser=argparse.ArgumentParser();parser.add_argument('--supplies-only',action='store_true');args=parser.parse_args()
 e=Emulator(OUT/'presentation-check');a=e.api;cases=[]
 def state():return 0 if e.read('wolf_scene')else a.memory('SRAM',e.sym['old_dirty'],1)[0]
 def press(port=0):
  a.command(f'PACKET_INPUT {port} OFF');a.frames(4)
  a.command(f'PACKET_INPUT {port} 8 16');a.frames(90)
  a.command(f'PACKET_INPUT {port} OFF');a.frames(4)
 def capture(label):a.screenshot(e.folder/(label+'.png'))
 def card_exact(card):
  data=active_card(card)
  pixels=b''.join(a.memory('SPIRAM',r<<9,64)for r in range(112))
  assert pixels==data[:7168],('Presentation artwork',card)
  assert a.memory('SRAM',e.sym['wolf_palette'],16)==data[7168:7184],('Presentation palette',card)
  assert e.read('video_row_base')==16 and e.read('video_row_limit')==160
  assert list(a.memory('SRAM',e.sym['wolf_cursor_y'],2))==[255,255]
 def supplies_table(players,clips,grenades,second=None):
  from build_presentation import hud_map
  page='wolf_hud1'if e.read('wolf_hud_front')else 'wolf_hud0'
  expected=hud_map([f'  P{2 if players==2 else 1}:',f'  CLIPS: {clips}',f'  GRENADES:{grenades}'])
  if players==3:
   right=hud_map(['P2:',f'CLIPS: {second[0]}',f'GRENADES:{second[1]}'])
   for row in range(3):expected[row*28+14:row*28+26]=right[row*28:row*28+12]
  assert a.memory('SRAM',e.sym[page],84)==expected,('Supplies table',players)
  # Two blank DAC-tile cells at either edge exceed eight bitmap pixels.
  for row in range(3):
   assert not any(expected[row*28:row*28+2])
   assert not any(expected[row*28+24:row*28+28])
 def finish(stage,rescued=5):
  # A camp failure now ends the game, so the following independent ending
  # fixture must start a new campaign before using the debug bypass.
  if not e.read('wolf_scene')and not state():start_local(e,3,True)
  skip_presentation(e,True)if not e.read('wolf_scene')else None
  put(e,0x5b,[1]);put(e,0x102,[stage]);put(e,0x105,[11,5]);put(e,Game.damage.offset,[11,27])
  put(e,0x40,[1]);put(e,0x1f4,[1]);put(e,0x14c,[rescued]);put(e,0x14e,[rescued]);a.frames(40)
  assert state()==14,('Missing clearance screen',stage,state())
  card_exact(14)
 try:
  if args.supplies_only:
   for players,clips,grenades in ((1,3,4),(2,2,5),(3,4,1)):
    a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
    start_local(e,players,True);a.frames(380);assert state()==2
    port=1 if players==2 else 0
    press(port);put(e,0x118,[clips,grenades]);put(e,Game.second_weapon.offset+1,[6,2])
    press(port);assert state()==29;card_exact(29)
    supplies_table(players,clips,grenades,(6,2));capture(f'supplies-safe-{players}')
    # The bitmap header also stays out of the outer eight logical pixels.
    pixels=active_card(29)[:7168]
    assert all(not any(pixels[y*64:y*64+4]+pixels[y*64+60:y*64+64])for y in range(112))
    press(port);assert e.read('wolf_scene')==1 and e.read('wolf_players')==players
    assert not e.read('wolf_error') and not e.read('video_misses') and not e.read('wolf_lost_inputs')
   report={'status':'passed','uze_sha256':hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest(),
    'scope':'Actual AVR supplies-card fixtures and advance into combat, not gameplay performance',
    'player_modes':[1,2,3],'independent_quantities':True,'bitmap_edge_margin_pixels':8,
    'blank_hud_cells_each_edge':2,'no_video_misses_or_lost_inputs':True}
   (OUT/'supplies-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));return
  a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
  assert not e.read('wolf_error') and not e.read('wolf_scene')
  capture('title');start_local(e,3,True)
  for _ in range(120):
   a.frames(1)
   if state()==1 and e.read('video_ready'):break
  else:raise AssertionError('Intro did not load')
  # Observe the selected span at actual scanout, with no SD reads in playback.
  events=[];previous=None;start=None;before=None;underruns=e.read('wolf_audio_underruns')
  for field in range(330):
   a.command('STEP_INTO');a.command(f'RUN_TO {e.sym["WolfVideo"]//2}');a.wait()
   assert state()==1 and not e.read('wolf_error')
   span=e.read('video_xbyte')
   if previous is not None and span!=previous:events.append(field)
   previous=span
   if before is None:before=a.command('SD_STATUS')
   if field==100:capture('intro')
  assert e.read('wolf_audio_underruns')==underruns,'Intro audio underrun'
  after=a.command('SD_STATUS');assert before['card']['cs_change_cycle']==after['card']['cs_change_cycle'],'Intro reads SD during playback'
  assert {b-a for a,b in zip(events,events[1:])}=={2},('Intro cadence',collections.Counter(b-a for a,b in zip(events,events[1:])))
  assert not e.read('video_misses') and not e.read('wolf_lost_inputs')
  a.frames(30);assert state()==2,('Automatic intro duration',state())
  card_exact(2);capture('map')
  press(1);assert e.read('wolf_players')==3,'Explicit co-op lost P2 during briefing'
  assert state()==8;card_exact(8);capture('briefing')
  put(e,0x118,[3,4]);put(e,Game.second_weapon.offset+1,[6,2])
  press();assert state()==29;card_exact(29);supplies_table(3,3,4,(6,2));capture('supplies')
  press();assert e.read('wolf_scene')==1 and e.read('wolf_players')==3
  # Five normal mission transitions preserve resources and use original
  # GameContinue logic; no testing refill is used inside these transitions.
  for stage in range(5):
   put(e,0x190,[0x56,0x34,0x12]);finish(stage)
   assert a.memory('SRAM',e.sym['wolf_game']+0x190,3)==bytes([0x56,0x44,0x12]),'Clearance bonus is not original BCD amount'
   capture(f'clear-{stage}');press();assert state()==15+stage;card_exact(15+stage);capture(f'post-{stage}')
   press();assert state()==3+stage,('Next mission map',stage,state())
   assert a.memory('SRAM',e.sym['wolf_game']+0x102,1)[0]==stage+1
   press();assert state()==9+stage;press();assert state()==29;press();assert e.read('wolf_scene')==1
   assert a.memory('SRAM',e.sym['wolf_game']+0x105,2)==bytes(2),'Stage entry did not heal and clear hurt'
   assert a.memory('SRAM',e.sym['wolf_game']+Game.damage.offset,2)==bytes(2),'Stage entry did not revive both players'
   cases.append({'stage':stage,'map':3+stage,'briefing':9+stage,'players':e.read('wolf_players')})
  # Camp failure does not advance to the airport.
  finish(4,0);press();assert state()==28;card_exact(28);capture('no-rescue')
  # Nonzero counters verify that the shorter labels retain numeric columns.
  put(e,0x181,[0x00,0x25,0,0x00,0x13,0,0x00,0x04,0,0x00,0x03,0])
  press();assert state()==31;card_exact(31)
  page='wolf_hud1'if e.read('wolf_hud_front')else 'wolf_hud0'
  stats=a.memory('SRAM',e.sym[page],84)
  decode=lambda row:''.join(' 'if c==0 else str(c-1)if c<=10 else chr(c-11+65)for c in row).rstrip()
  assert decode(stats[:26])=='GUN 0025 HIT 0013 ACC  52'
  assert decode(stats[28:54])=='GRE 0004 HIT 0003 ACC  75'
  capture('statistics')
  press();assert state()==32;card_exact(32);capture('game-over')
  press();assert state()==0 and not e.read('wolf_scene')
  outcomes=[]
  for rescued in range(6):
   finish(5,rescued);press();assert state()==20;card_exact(20)
   page='wolf_hud1'if e.read('wolf_hud_front')else 'wolf_hud0'
   assert a.memory('SRAM',e.sym[page]+49,1)==bytes([1+rescued]),'Getaway rescue caption is stale'
   press();ending=21+(3 if rescued>=4 else 2 if rescued>=2 else rescued)
   assert state()==ending;card_exact(ending);capture(f'ending-{rescued}')
   # Execute the original tally instructions against the exact pre-tally BCD.
   seed=bytes([0x56,0x94,0x99 if rescued&1 else 0x19]);put(e,0x190,seed)
   source=SourceGame(False);source.cpu.set_breakpoint(0xff00)
   for off,value in enumerate(seed):source.set(0xc190+off,value)
   source.set(0xc14e,rescued);source.call(0x3e04)
   expected=bytes(source.sms.ram[0x190:0x193])
   press();assert state()==25;card_exact(25)
   page='wolf_hud1'if e.read('wolf_hud_front')else 'wolf_hud0'
   assert not any(a.memory('SRAM',e.sym[page]+56,28)),'Tally has names/numbers only, without an instruction footer'
   actual=a.memory('SRAM',e.sym['wolf_game']+0x190,3)
   assert actual==expected,('Original final bonus',rescued,list(expected),list(actual))
   capture(f'tally-{rescued}');difficulty=a.memory('SRAM',e.sym['wolf_game']+0x7b,1)[0];press()
   assert state()==(28 if rescued==0 else 1),('Ending return path',rescued,state())
   if rescued:assert a.memory('SRAM',e.sym['wolf_game']+0x190,3)==actual,'Repeat campaign discarded the score'
   if rescued:assert a.memory('SRAM',e.sym['wolf_game']+0x7b,1)==bytes([(difficulty+1)&3]),'Repeat campaign difficulty was lost'
   outcomes.append({'rescued':rescued,'ending_card':ending,'source_tally_bcd':list(actual)})
  a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
  start_local(e,2,True);assert state()==1 and e.read('wolf_players')==2
  a.frames(380);assert state()==2
  press(1);put(e,0x118,[2,5]);press(1);assert state()==29
  supplies_table(2,2,5);capture('supplies-p2-only')
  page='wolf_hud1'if e.read('wolf_hud_front')else 'wolf_hud0'
  assert a.memory('SRAM',e.sym[page]+3,1)==b'\x03','P2-only supplies label is incorrect'
  press(1);assert e.read('wolf_scene')==1 and e.read('wolf_players')==2
  assert not e.read('wolf_error') and not e.read('video_misses') and not e.read('wolf_lost_inputs')
  a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
  start_local(e,1,True);a.frames(380);assert state()==2
  press();put(e,0x118,[4,1]);press();assert state()==29
  supplies_table(1,4,1);capture('supplies-p1-only')
  report={'status':'passed','uze_sha256':hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest(),
   'scope':'Real AVR presentation paths with explicit completed-mission fixtures; not unassisted campaign completion',
   'intro_visible_picture_intervals_fields':dict(collections.Counter(b-a for a,b in zip(events,events[1:]))),
   'intro_playback_SD_reads':False,'mission_transitions':cases,'rescue_outcomes':outcomes,
   'native_text_and_artwork':True,'supplies_tables_modes':[1,2,3],'independent_supplies_values':True,'explicit_coop_through_briefing':True,'failed_camp_ends_game':True,'full_health_on_all_mission_transitions':True,
   'raster_misses':e.read('video_misses'),'lost_input_fields':e.read('wolf_lost_inputs')}
  (OUT/'presentation-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
 finally:e.close()
if __name__=='__main__':main()
