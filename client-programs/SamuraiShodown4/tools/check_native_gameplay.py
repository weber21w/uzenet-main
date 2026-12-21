"""Compile gameplay and tick-queue regressions and retain their provenance."""
import hashlib
import json
import subprocess
import sys
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/audio-fifo'
def sha(path):return hashlib.sha256((ROOT/path).read_bytes()).hexdigest()
# Regression vectors are retained resources. Re-exporting requires optional
# research captures and must not be a prerequisite for testing a source edit.
if '--refresh-vectors' in sys.argv:
    sys.argv.remove('--refresh-vectors')
    for exporter in ('super_victims','super_combat_vectors','normal_hit_vectors',
                     'reaction_runtime_vectors','reaction_timing','airguard_meter'):
        subprocess.run([sys.executable,f'tools/export_{exporter}.py'],cwd=ROOT,check=True)
game_object=ROOT/'build/native-game.o'
subprocess.run(['gcc','-std=c99','-Wall','-Wextra','-Werror','-O2','-c','fifo_display/game.c','-o',str(game_object)],cwd=ROOT,check=True)
for suite,report in [('test_air_normals','air-normal-checks'),('test_round_timer','round-timer-checks'),('test_interactions','interaction-native-checks'),('test_frontend','frontend-native-checks'),('test_expanded_fighters','expanded-fighter-checks'),('test_title_combat','title-combat-checks'),('test_charge_fighters','charge-fighter-checks'),('test_selection','selection-native-checks'),('test_presentation','presentation-native-checks'),('test_sagat','sagat-native-checks'),('test_super_victims','super-victim-checks'),('test_melee_supers','melee-super-checks'),('test_super_combat','super-combat-checks'),('test_super_animations','super-animation-checks'),('test_round_end','round-end-checks'),('test_game_voices','game-voice-checks'),('test_game','native-combat-checks'),
                     ('test_gen_voice_cues','gen-voice-cue-native-checks'),('test_menus','menus-native-checks'),('test_production_controls','production-controls-native-checks'),('test_animation_endings','animation-endings-checks'),
                     ('test_reactions_runtime','reaction-runtime-checks'),
                     ('test_reaction_timing','reaction-timing-checks'),
                     ('test_airguard_hud','airguard-hud-checks'),
                     ('test_airguard_meter','airguard-meter-checks'),
                     ('test_original_motion','original-motion-checks'),
                     ('test_original_profiles','original-profiles-checks'),
                     ('test_specials','special-combat-checks'),
                     ('test_air_specials','air-combat-checks'),
                     ('test_original_gameplay','original-gameplay-checks'),
                     ('test_all_normals','all-normals-checks'),
                     ('test_original_impacts','original-impacts-checks'),
                     ('test_original_cancels','original-cancels-checks'),
                     ('test_input_queue','input-queue-checks'),
                     ('test_frame_budget','frame-budget-native-checks')]:
    if len(sys.argv)>1 and suite not in sys.argv[1:]:continue
    executable=ROOT/f'build/{suite}.exe'
    subprocess.run(['gcc','-std=c99','-Wall','-Wextra','-Werror','-O2',
                    f'tools/{suite}.c',*([] if suite=='test_round_timer' else [str(game_object)]),'-o',str(executable)],
                   cwd=ROOT,check=True)
    result=subprocess.run([str(executable)],cwd=ROOT,text=True,capture_output=True)
    if result.returncode:print(result.stdout+result.stderr,flush=True);result.check_returncode()
    paths=[f'tools/{suite}.c','fifo_display/game.c','fifo_display/game.h','fifo_display/presentation.h','fifo_display/presentation_data.h','fifo_display/voice_events.h','fifo_display/super_moves.h','fifo_display/super_data.h','fifo_display/sagat_moves.h','fifo_display/sagat_data.h','fifo_display/sequence_moves.h','fifo_display/fighter_registry.h','fifo_display/fighter_registry_data.h','fifo_display/fighter_tables.h',
           'fifo_display/original_rules.h','fifo_display/normal_moves.h','fifo_display/normals_data.h',
           'fifo_display/input_queue.h','fifo_display/normal_impact.h','fifo_display/impact_data.h',
           'fifo_display/normal_cancel.h','fifo_display/cancel_data.h','fifo_display/motion_profiles.h',
           'fifo_display/motion_data.h','fifo_display/original_motion.h','fifo_display/pose_counts.h','fifo_display/special_data.h','fifo_display/special_moves.h',
           'fifo_display/air_moves.h','fifo_display/air_data.h','fifo_display/juggle_data.h','fifo_display/idle_data.h','fifo_display/reactions.h','fifo_display/reaction_data.h']
    paths+=['fifo_display/interactions.h','fifo_display/interaction_data.h','fifo_display/frame_budget.h']
    (OUT/f'{report}.json').write_text(json.dumps(dict(passed=True,
        output=result.stdout.strip().splitlines(),sha256={p:sha(p) for p in paths}),indent=2)+'\n')
    print(result.stdout,end='')
