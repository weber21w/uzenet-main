"""Independent source callback boundaries and unchanged voice-trait storage."""
import json
import re
import unittest
from native_picture import asset_dir
from source_object_flags import function
from source_wasted_audio import audio, VOICE_BASE, RELEASE_FLAG
from source_quick_audio import audio as quick_audio, VOICE_BASE as QUICK_BASE


class WastedEvents(unittest.TestCase):
    def test_common_slam_voices_before_impact_and_damage(self):
        ground = function('MKSLAM.C', 'ground_slammed_init')
        self.assertEqual(ground.count('group_sound(2);'), 1)
        self.assertLess(ground.index('do_next_a9_frame('), ground.index('group_sound(2);'))
        self.assertLess(ground.index('group_sound(2);'), ground.index('shake_n_sound();'))
        common = function('MKSLAM.C', 'common_slam')
        self.assertLess(common.index('ground_slammed_init();'), common.index('damage_to_me('))

    def test_kano_has_one_voice_at_first_bounce_and_none_at_air_grab_entry(self):
        body = function('MKSLAM.C', 'air_slamed_by_kano')
        self.assertEqual(body.count('group_sound(2);'), 1)
        self.assertLess(body.index('flight('), body.index('group_sound(2);'))
        self.assertLess(body.index('group_sound(2);'), body.index('shake_n_sound();'))
        self.assertLess(body.index('shake_n_sound();'), body.index('damage_to_me('))
        for name in ('air_slam_init', 'flipped_pause'):
            self.assertNotIn('group_sound(2);', function('MKSLAM.C', name))

    def test_cyrax_owner_and_victim_each_request_their_source_voice(self):
        owner = function('MKSLAM.C', 'robo2_slam')
        victim = function('MKSLAM.C', 'thrown_by_robo2')
        self.assertEqual(owner.count('his_group_sound(2);'), 1)
        self.assertLess(owner.index('rsnd_ground();'), owner.index('his_group_sound(2);'))
        self.assertLess(owner.index('his_group_sound(2);'), owner.index('xfer_to_thrown('))
        self.assertEqual(victim.count('group_sound(2);'), 1)
        self.assertLess(victim.index('group_sound(2);'), victim.index('rsnd_ground();'))

    def test_original_four_ground_throw_continuations_do_not_get_common_slam_voice(self):
        for name in ('thrown_by_kano', 'thrown_by_sz', 'thrown_by_sonya'):
            body = function('MKSLAM.C', name)
            self.assertNotIn('group_sound(2);', body)
            self.assertNotIn('common_slam(', body)
        from source_object_flags import SOURCE
        self.assertIn('#define thrown_by_lk thrown_by_sonya', (SOURCE/'MKSLAM.H').read_text())

    def test_all_source_victim_voice_entries_and_unused_group_are_exported(self):
        clips=json.loads((asset_dir()/'audio.json').read_text())['clips']
        rule=audio();self.assertEqual(len(clips),VOICE_BASE+14)
        for n,c in enumerate(clips[VOICE_BASE:]):
            if n in rule['reachable']:
                self.assertEqual(c['kind'],'sfx');self.assertGreater(c['bytes'],0)
                self.assertEqual(c['event'],rule['voices'][n]);self.assertEqual(c['sample_rate'],15734)
            else:self.assertEqual((c['kind'],c['bytes']),('omitted',0))

    def test_voice_traits_reuse_old_offsets_and_leave_all_other_fields_intact(self):
        out = asset_dir()
        meta = json.loads((out/'runtime-rules.json').read_text())
        data = (out/'FRONT.DAT').read_bytes()
        start = meta['front_offset'] + meta['tables']['fighters']['offset']
        from pathlib import Path
        fixture=Path(__file__).resolve().parents[1]/'tools/reference/audio-migration-baseline.json'
        previous=json.loads(fixture.read_text())
        self.assertEqual(data[start:start+88],bytes.fromhex(previous['fighter_traits_before_voices_hex']))
        self.assertEqual(RELEASE_FLAG, 16)


if __name__ == '__main__':
    unittest.main()
