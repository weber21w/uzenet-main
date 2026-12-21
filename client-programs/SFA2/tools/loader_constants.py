"""Resolve the game's numeric C asset macros into plain assembler constants."""
import ast,re
NAMES='FT_special_push_steps FT_idle_frames FT_special_recovery FT_impact_recovery FT_normal_juggle FT_normal_contact_limits FT_normal_shapes FT_motion_shapes FT_reaction_shapes FT_air_shapes FT_special_hurt_frames FT_special_hurt_shapes FT_normal_moves FT_normal_entries FT_normal_impacts FT_impact_entry_ids FT_normal_neutral FT_normal_special_window FT_motion_profiles FT_motion_frames FT_special_impacts FT_special_frame_impacts FT_projectile_profiles FT_projectile_frames FT_super_shot_impacts FT_air_profiles FT_air_frames FT_reaction_profiles FT_reaction_frames FT_impact_variance FT_impact_combo_defense FT_impact_low_health SPECIAL_TABLE_special_variance SPECIAL_TABLE_special_combo_defense SUPER_FRAMES_OFFSET SUPER_COMBAT_OFFSET COMMAND_GRAB_BANK COMMAND_GRAB_DIRECTORY COMMAND_GRAB_RECORDS SAGAT_TECH_PROFILE FT_super_profiles FIGHTER_REGISTRY_OFFSET PRESENTATION_OFFSET INTERACTION_OFFSET WALK_TOP WALK_BOTTOM WALK_HEIGHT SFA2_HUD_LINES WALK_FLOOR_START PROJECTILE_HEIGHT WALK_BOUNDS_OFFSET MENU_IDLE_SLOT MENU_IDLE_BOUNDS FRAME_TABLE_OFFSET HUD_DARK HUD_LIGHT HUD_LIFE SUPER_BG_COLOR WALK_HUD_OFFSET WALK_FEET PROJECTILE_WIDTH MENU_CURSOR_FIRST KO_BG_SLOT Z_BG_OFFSET SFA2_SELECT_CROP SFA2_SELECT_HEIGHT WALK_SCROLL_PREFIX WALK_SCROLL_CONSTANT ARCHIVE_BYTES MUSIC_SLOT ARCHIVE_VERSUS_BASE ARCHIVE_AUDIO_DIRECTORY AUDIO_DIRECTORY_BYTES AUDIO_DIRECTORY_SLOT FIGHTER_DIRECTORY_SLOT MUSIC_DIRECTORY_SLOT BOOT_PLAN_SLOT BOOT_PLAN_COUNT BOOT_RESIDENT_BYTES SPARK_DISK SPARK_SLOT SPARK_BYTES SELECT_DISK_OFFSET SELECT_BG_OFFSET VS_BG_SLOT WALK_SPRITE_OFFSET ALTERNATE_GRAPHICS_DELTA WALK_BG_OFFSET SUPER_BG_OFFSET DIALOGUE_SLOT DIALOGUE_DISK FMV_DISK FMV_FRAMES FMV_FRAME_BYTES FMV_DISK_FRAME_BYTES FIRST_RENDER_LINE SFA2_VISIBLE_HEIGHT FIGHTER_COUNT'.split()
def generate(root,out,height):
 defs={}
 for f in [*(out/n for n in ('special_assets.h','super_assets.h','fighter_table_refs.h','fighter_registry_assets.h','presentation_assets.h','interaction_assets.h','assets.h','archive_assets.h','spark_assets.h','frontend_assets.h','dialogue_assets.h','fmv_assets.h','menu_assets.h','announcer_assets.h','stage_scroll.h','frames.inc')),root/'fifo_display/videoMode.def.h',root/'fifo_display/fighter_registry_data.h']:
  for k,v in re.findall(r'(?m)^#define (\w+) ([^\r\n]+)',f.read_text()):defs[k]=v
 defs['SFA2_HEIGHT']=str(height)
 def number(k):
  s=defs[k].split('/*')[0];s=re.sub(r'\b(0x[0-9a-fA-F]+|\d+)(?:[uU][lL]?|[lL][uU]?|[lL]{2}[uU]?)\b',r'\1',s)
  def visit(x):
   if isinstance(x,ast.Constant)and type(x.value)is int:return x.value
   if isinstance(x,ast.Name):return number(x.id)
   if isinstance(x,ast.UnaryOp):
    v=visit(x.operand)
    if isinstance(x.op,ast.USub):return -v
    if isinstance(x.op,ast.UAdd):return v
    if isinstance(x.op,ast.Invert):return ~v
   if isinstance(x,ast.BinOp):
    a,b=visit(x.left),visit(x.right)
    for cls,op in [(ast.Add,lambda:a+b),(ast.Sub,lambda:a-b),(ast.Mult,lambda:a*b),(ast.Div,lambda:a//b),(ast.FloorDiv,lambda:a//b),(ast.LShift,lambda:a<<b),(ast.RShift,lambda:a>>b),(ast.BitOr,lambda:a|b),(ast.BitAnd,lambda:a&b)]:
     if isinstance(x.op,cls):return op()
   raise ValueError((k,ast.dump(x)))
  return visit(ast.parse(s,mode='eval').body)
 values={k:number(k)for k in NAMES+['ARCHIVE_MENU_IDLE','MENU_IDLE_BYTES']}
 for k in ('DIALOGUE_DIRECTORY_SLOT','DIALOGUE_AUDIO_BASE','DIALOGUE_SCENE_COUNT','BOOT_MENU_PLAN_END','BOOT_MENU_RESIDENT_BYTES','BOOT_MENU_INITIAL_PLAN_END',
           'DIALOGUE_MUSIC_FIRST_SLOT','DIALOGUE_MUSIC_SECOND_SLOT','DIALOGUE_MUSIC_THIRD_SLOT','DIALOGUE_MUSIC_SEGMENT_BYTES',
           'DIALOGUE_RESTORE_MUSIC_DISK','DIALOGUE_RESTORE_MUSIC_BYTES','PRESENTATION_STRIDE','PRESENTATION_DIRECTORY_BYTES'):
  if k in defs:values[k]=number(k)
 tables={'UiIdleCounts':defs['MENU_IDLE_COUNTS'],'UiScrollRates':defs['WALK_SCROLL_TAIL']}
 (out/'presentation_tables.inc').write_text('\n'.join(name+': .byte '+','.join(map(str,ast.literal_eval(value.replace('{','[').replace('}',']')))) for name,value in tables.items())+'\n')
 (out/'loader_runtime.inc').write_text(''.join('#define L_'+k+' '+str(v)+'\n'for k,v in values.items()))
 return values
