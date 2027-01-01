"""The shipped jump-pose payload and newly reachable effects match native data."""
import json,struct,unittest
from pathlib import Path
from native_picture import Pictures,asset_dir
from psx_assets import Disc,Fighter
from psx_audio import SoundBank
from source_jump import poses,callback_wakes,CALLBACK,FIELDS,FLIP_WHOOSH_BASE,verify
from source_run import audio,reachable_voices,RUN_VOICE_BASE
from source_movement import jump_audio,JUMP_VOICE_BASE

class JumpPayload(unittest.TestCase):
 @classmethod
 def setUpClass(cls):
  cls.out=asset_dir();root=Path(__file__).resolve().parents[1];cls.disc=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')));cls.exe=cls.disc.get('MK3.EXE');cls.bank=SoundBank(cls.disc);cls.clips=json.loads((cls.out/'audio.json').read_text())['clips']
 @classmethod
 def tearDownClass(cls):cls.disc.file.close()
 def test_all_exported_poses_and_callback_bits_match_source_execution(self):
  pictures=Pictures(self.out);blob=(self.out/'MK.DAT').read_bytes();meta=json.loads((self.out/'jump-poses.json').read_text());t=meta['table'];self.assertEqual(t['fields'],FIELDS);self.assertEqual(t['bytes'],8*6*FIELDS*2);offset=t['offset']
  for name,f in [('KANO',1),('SUBZERO',2),('SONYA',3),('LKANG',5),('ROBO1',6),('ROBO2',4),('SWAT',7),('ROBO3',8)]:
   fighter=Fighter(self.disc.get(name+'/'+name+'.BIN'),self.exe);mapping={r:p for n in (22,26,27) for r,p in zip(fighter.animation(n),pictures.animation(f,n))}
   for kind in range(3):
    for end in (40,39):
     sounds=set(callback_wakes(end)) if kind else set()
     for age,raw in enumerate(poses(fighter,kind,end)):
      expected=(0x7fff if raw is None else mapping[raw])|(CALLBACK if age in sounds else 0)
      self.assertEqual(struct.unpack_from('<H',blob,offset)[0],expected,(f,kind,end,age));offset+=2
  self.assertEqual(offset,t['offset']+t['bytes'])
 def test_fixed_roster_reclaims_only_unreachable_voice_group_two(self):
  self.assertEqual(reachable_voices(audio(),RUN_VOICE_BASE),[75,76,78,79,80,81]);self.assertEqual(reachable_voices(jump_audio(),JUMP_VOICE_BASE),[86,87,89,90,92])
  meta=json.loads((self.out/'audio.json').read_text());blob=(self.out/'AUDIO.DAT').read_bytes()
  for i in (77,88):
   self.assertEqual(self.clips[i]['kind'],'omitted');self.assertEqual(self.clips[i]['bytes'],0);self.assertEqual(self.clips[i]['source_rule'],'Fixed roster does not use voice group2')
   a=meta['effect_table']['disk_offset']+i*6;self.assertEqual(blob[a:a+6],bytes(6))
 def test_both_flip_samples_match_source_player_events_and_supplied_wess(self):
  rule=verify(self.exe)
  for p,(event,label) in enumerate(zip(rule['player_events'],rule['player_labels'])):
   clip=self.clips[FLIP_WHOOSH_BASE+p];pcm,source=self.bank.pcm(event)
   self.assertEqual(clip['sequence'],event);self.assertEqual(clip['event'],label);self.assertEqual(clip['sample_sha256'],source['sample_sha256']);self.assertGreater(clip['bytes'],0);self.assertGreater(len(pcm),0)

if __name__=='__main__':unittest.main()
