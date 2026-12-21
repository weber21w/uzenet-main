"""Linked game-only kernel specialization; legacy profile stays generic."""
import json,unittest
from pathlib import Path
from test_scanout import AVR,symbols

class Kernel(unittest.TestCase):
    def test_fixed_callback_is_disarmed_until_main_and_calls_once(self):
        s=symbols('combat');cycles={}
        self.assertEqual(s['scratch_capacity'],53)
        for armed in (0,1,255):
            cpu=AVR('combat');cpu.mem[s['game_vsync_enabled']]=armed
            # Replace only the callback body with a marker and return. Execute
            # the actual linked dispatch to catch startup gating and double calls.
            cpu.r[24]=123
            pc=s['MusicVsync'];cpu.code[pc]=(4,'sts','0x2000,r24',None)
            cpu.code[pc+4]=(2,'ret','',None)
            cpu.run(s['game_vsync_begin'],s['game_vsync_end'])
            self.assertEqual(cpu.mem[0x2000],123 if armed else 0)
            self.assertFalse(cpu.calls);self.assertEqual(cpu.r[1],0)
            cycles[str(armed)]=cpu.cycles-(2 if armed else 0) # exclude marker
        for name in ('pre_vsync_user_callback','post_vsync_user_callback',
                     'ram_tiles','overlay_vram','sprites_tile_banks','Screen',
                     'free_tile_index','user_ram_tiles_c','font_tile_index',
                     'combat_pause','combat_stress','rupees','blocked','anim_phase',
                     'hits','kills','damage','animation_updates'):
            self.assertNotIn(name,s)
        old=symbols('m14test')
        for name in ('pre_vsync_user_callback','post_vsync_user_callback',
                     'ram_tiles','sprites_tile_banks','Screen'):
            self.assertIn(name,old)
        report=dict(passed=True,fixed_dispatch_cycles=cycles,
                    scratch_tiles=s['scratch_capacity'],
                    startup_callback_gated=True,legacy_state_collected=True,
                    unused_diagnostic_globals_collected=True,
                    legacy_profile_retains_generic_state=True)
        target=Path(__file__).resolve().parents[1]/'default/combat/kernel-instructions.json'
        target.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))

if __name__=='__main__':unittest.main(verbosity=2)
