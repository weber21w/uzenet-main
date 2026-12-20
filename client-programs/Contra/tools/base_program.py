"""What the Base 1 program takes from the disassembly."""
import recompile as R
ROOTS=['level_routine_04','level_routine_08','level_routine_09','level_routine_0a']
ENEMY='weapon_item_routine_ptr_tbl weapon_box_routine_ptr_tbl enemy_bullet_routine_ptr_tbl wall_cannon_routine_ptr_tbl wall_plating_routine_ptr_tbl boss_eye_routine_ptr_tbl roller_routine_ptr_tbl grenade_routine_ptr_tbl wall_turret_routine_ptr_tbl wall_core_routine_ptr_tbl indoor_soldier_routine_ptr_tbl jumping_soldier_routine_ptr_tbl grenade_launcher_routine_ptr_tbl four_soldiers_routine_ptr_tbl indoor_soldier_gen_routine_ptr_tbl indoor_roller_gen_routine_ptr_tbl eye_projectile_routine_ptr_tbl'.split()
FACTS=dict(CURRENT_LEVEL=[1],LEVEL_SCROLLING_TYPE=[0],DEMO_MODE=[0],LEVEL_LOCATION_TYPE=[1,0x80],GAME_COMPLETION_COUNT=[0],
 AUTO_SCROLL_TIMER_00=[0],AUTO_SCROLL_TIMER_01=[0],LEVEL_SOLID_BG_COLLISION_CHECK=[0],PPU_READY=[0])
STUBS={k:'' for k in 'init_APU_channels load_alternate_graphics load_A_offset_graphic_data load_palettes_color_to_cpu load_palette_indexes load_supertiles_screen_indexes load_column_of_tiles_to_cpu_buffer write_col_attribute_to_cpu_memory load_bank_2_alternate_tile_loading animate_indoor_fence'.split()}
STUBS.update(play_sound='xy',init_APU_channels='xy',load_bank_3_update_nametable_supertile='x',load_bank_3_update_nametable_tiles='x')
def reach(p=None):
    p=p or R.Program();facts={p.const[k]:R.mask(*v) for k,v in FACTS.items()}
    return p,R.Reach(p,ROOTS,facts,STUBS,ENEMY,INDIRECT,zeros=ZEROS)
INDIRECT={'$0008':[f'player_bullet_routine_{k}0{n}_ptr_tbl' for k in('','indoor_') for n in range(1,6)]}
# No background tile is solid indoors: every lookup returns 0 (level_2_header).
ZEROS='get_bg_collision_far get_bg_collision get_enemy_bg_collision floor_get_next_row_bg_collision find_floor_collision read_bg_collision_byte_unsafe bg_collision_logic read_bg_collision_byte'.split()
for k in ZEROS:STUBS[k]='x'
NOOP={'load_bank_number','load_previous_bank','set_graphics_zero_mode','load_palette_indexes','load_bank_2_alternate_tile_loading','load_bank_2_exe_soldier_generation','load_palettes_color_to_cpu','draw_player_bullet_sprites'}
for k in NOOP:STUBS[k]='axyczn'
if __name__=='__main__':
    p,r=reach();print('instructions',len(r.code),'one-way',sum(len(v)==1 for v in r.taken.values()),'stubs',r.stubbed)
    cur=None;count={}
    for n in range(len(p.items)):
        i=p.items[n]
        for l in i.labels:
            if '@' not in l:cur=l
        if n in set() :pass
    live=set(r.code);cur=None
    for i in p.items:
        for l in i.labels:
            if '@' not in l:cur=l
        if i.index in live:count.setdefault(cur,0);count[cur]+=1
    print('fell',[p.items[k] for k in r.fell]);print(' '.join(f'{k}:{v}' for k,v in count.items()))
