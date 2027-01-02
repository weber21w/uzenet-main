"""Pin the source voice groups and the unchanged 20-byte normal ABI."""
import json,struct,unittest
from native_picture import asset_dir
from source_quick_audio import audio,voice_base,VOICE_BASE,ROSTER

class QuickVoices(unittest.TestCase):
 def test_source_groups_and_silent_robots(self):
  a=audio()
  self.assertEqual(a['groups'],[3,4,0,6,5,5,1,5])
  self.assertEqual(a['voices'],['GS_ATK_GIRL1','GS_ATK_GIRL2','GS_ATK_VP1','GS_ATK_VP2','GS_ATK_DF1','GS_ATK_DF2','GS_ATK_EB1','GS_ATK_EB2','GS_ATK_JH1','GS_ATK_JH2',None,None,'GS_ATK_KANG1','GS_ATK_KANG2'])
  self.assertEqual(a['reachable'],[0,1,2,3,6,7,8,9,12,13])
 def test_only_explicit_ground_entry_calls(self):
  for slot,f in enumerate(ROSTER):
   for k in range(12):
    expected=VOICE_BASE+audio()['groups'][slot]*2 if k in (0,1,2,3,5,6,7,11) and f in (1,2,3,5,7) else 255
    self.assertEqual(voice_base(f,k),expected,(f,k))
 def test_exported_rules_keep_damage_chip_and_three_branches(self):
  out=asset_dir();data=(out/'MK.DAT').read_bytes();meta=json.loads((out/'combat.json').read_text())
  self.assertEqual(len(meta['fighters']),8)
  for f,r in zip(ROSTER,meta['fighters']):
   for k,n in enumerate(r['normals']):
    self.assertEqual(n['voice_base'],voice_base(f,k))
    wanted=struct.pack('<3I8B',*n['offsets'],*n['lengths'],n['startup_ticks'],n['active_end'],n['voice_base'],n['damage'],n['chip'])
    self.assertEqual(data[n['rule_address']:n['rule_address']+20],wanted,(f,k))
 def test_reachable_samples_are_ps1_and_unreachable_are_empty(self):
  self.assertIn('#define MK_QUICK_VOICE_BASE 95',(asset_dir()/'audio_assets.h').read_text())
  clips=json.loads((asset_dir()/'audio.json').read_text())['clips']
  self.assertEqual(len(clips),123)
  for n,c in enumerate(clips[VOICE_BASE:VOICE_BASE+14]):
   if n in audio()['reachable']:
    self.assertEqual(c['kind'],'sfx');self.assertGreater(c['bytes'],0)
    self.assertEqual(c['event'],audio()['voices'][n])
   else:self.assertEqual((c['kind'],c['bytes']),('omitted',0))

if __name__=='__main__':unittest.main()
