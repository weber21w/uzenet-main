"""Embedded strike data remains byte-identical to the verified native rules.

The digests are the original PGM records from verified UZE 8cb7c4fd1473,
whose geometry/reactions were recovered from SCUS_94201 and UMK3 source.
Relocation must preserve internal block aliases (notably combo block18 ->34).
"""
import hashlib,json,struct,unittest
from native_picture import asset_dir

ROOT=asset_dir()

class NativeStorage(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data=(ROOT/'MK.DAT').read_bytes();cls.rule=json.loads((ROOT/'extended.json').read_text())['strike_storage']
    def check(self,address,length,digest):self.assertEqual(hashlib.sha256(self.data[address:address+length]).hexdigest(),digest)
    def test_extended_strikes(self):self.check(self.rule['offset'],288,'490a2a23e095becd96959d01cde0af1fe522f7a31dd6cd9800f31f090760fe91')
    def test_combo_strikes_and_internal_block_aliases(self):self.check(self.rule['offset']+self.rule['combo_start']*12,84,'fbac1cebdcafe8a4fb57eb417277cc70dd0a5c018ccd3d00ed16110ef91f6f3a')
    def test_preflight_strikes(self):self.check(self.rule['preflight'],20,'272e8ee89ba6b23fe83e250f9c6121f76a36dc242f53a2a1e2a9d8aff2bcbb7f')
    def test_effect_addresses_and_lengths_preserve_verified_streams(self):
        # Audio may move when graphics grow. Pin the actual verified clip
        # bytes, rather than their former absolute SPI addresses. Omitted
        # fighter slots35/36 now carry Sonya's bicycle effect and voice, and
        # Scorpion's 17/24/42 Sektor's name, wins and teleport;
        # 15/22/33 Cyrax's name, wins and net; Cage's 18 Stryker's name. The
        # fight call, bike voice and swipe moved from 25/36/43 to 65/66/67
        # for Stryker's wins, grenade throw and baton, byte for byte.
        meta=json.loads((ROOT/'audio.json').read_text())['effect_table'];offset=meta['disk_offset']
        data=(ROOT/'AUDIO.DAT').read_bytes()
        self.assertEqual(meta['bytes'],len(json.loads((ROOT/'audio.json').read_text())['clips'])*6)
        clips=json.loads((ROOT/'audio.json').read_text())['clips'];moved={25:65,36:66,43:67}
        # The Run/audio update omits unreachable Cage/fatality slots11/29/44
        # and replaces inherited Raiden teleport40 with robot drop42/72.
        # This digest pins the remaining bytes from release cffa4d60ce1d;
        # it is unchanged by deduplication and relocation.
        unchanged=b''.join(data[clips[moved.get(i,i)]['disk_offset']:clips[moved.get(i,i)]['disk_offset']+clips[moved.get(i,i)]['bytes']]
            for i in range(45) if i not in (11,15,17,18,22,24,29,33,35,40,42,44))
        # Distinct fixtures preserve the legacy storage check and the full
        # line-rate conversion. The15734 fixture is additionally checked by
        # check_audio_resampling against every supplied source clip.
        rate=json.loads((ROOT/'audio.json').read_text())['sample_rate']
        streams={15180:'795d8493db8ac6862acefd8b71c80d763857e1a08e1ba77db95a8fc9bece7179',
                 15734:'8ea705a22ae76435f990a7e61053b807fce1b4bdb658f77e8feb92840f6dd23d'}
        self.assertIn(rate,streams);self.assertEqual(hashlib.sha256(unchanged).hexdigest(),streams[rate])
        self.assertEqual([clips[i]['event'] for i in (35,66,67)],['ST_SONYA_BIKE','ST_SONYA_BIKE_VOICE','ST_KANO_AX'])
        self.assertEqual([clips[i]['event'] for i in (18,36,43,68)],['TS_SK_STRYKER','ST_SWAT_BOMB_THROW','ST_SWAT_STICK','ST_SWAT_BOMB_EXP'])
        for i in (11,29,44):self.assertEqual(clips[i]['bytes'],0)
        for i in (40,42,72):
            self.assertEqual(clips[i]['event'],'ST_ROBO_DROP')
            fixtures={15180:(4810,'3c7cc0b562cb3ded782505191acdf69253cfb02f622c902e89ed75f7517104c4','42146873ad7ecd8f2f7878740b68aa2f092a6a348d548df95cbe3871f492a43c'),
                      15734:(4984,'2c57562e84314af3dfecd1aff17d63b7e53dd42a847be41d62a90bb1a68b9036','7447ab808a55301d618ce425ebaceffeda676762d800708f686069257b54c1a0')}
            size,decoded_hash,encoded_hash=fixtures[rate]
            self.assertEqual((clips[i]['offset'],clips[i]['bytes']),(clips[40]['offset'],size))
            self.assertEqual(clips[i]['decoded_sha256'],decoded_hash)
            encoded=data[clips[i]['disk_offset']:clips[i]['disk_offset']+clips[i]['bytes']]
            self.assertEqual(hashlib.sha256(encoded).hexdigest(),encoded_hash)
        for i,clip in enumerate(clips):
            expected=struct.pack('<IH',clip['offset'],clip['bytes']//2) if clip['kind']=='sfx' else bytes(6)
            self.assertEqual(data[offset+i*6:offset+i*6+6],expected)

if __name__=='__main__':unittest.main()
