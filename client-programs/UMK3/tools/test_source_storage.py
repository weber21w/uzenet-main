"""Embedded strike data remains byte-identical to the verified native rules.

The digests are the original PGM records from verified UZE 8cb7c4fd1473,
whose geometry/reactions were recovered from SCUS_94201 and UMK3 source.
Relocation must preserve internal block aliases (notably combo block18 ->34).
"""
import hashlib,json,struct,unittest
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]/'build/actors'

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
        unchanged=b''.join(data[clips[moved.get(i,i)]['disk_offset']:clips[moved.get(i,i)]['disk_offset']+clips[moved.get(i,i)]['bytes']]
            for i in range(45) if i not in (15,17,18,22,24,33,35,42))
        self.assertEqual(hashlib.sha256(unchanged).hexdigest(),'318ae4ab2978058f7b9ec362c2d40ad530db44fc9f7e24437985075d7627f5cd')
        self.assertEqual([clips[i]['event'] for i in (35,66,67)],['ST_SONYA_BIKE','ST_SONYA_BIKE_VOICE','ST_KANO_AX'])
        self.assertEqual([clips[i]['event'] for i in (18,36,43,68)],['TS_SK_STRYKER','ST_SWAT_BOMB_THROW','ST_SWAT_STICK','ST_SWAT_BOMB_EXP'])
        self.assertEqual(clips[44]['decoded_sha256'],'e2dd623c937499a85758f5de752e3c9d7d5e093ebc99e8e0da37a1ea28ca3014')
        for i,clip in enumerate(clips):
            expected=struct.pack('<IH',clip['offset'],clip['bytes']//2) if clip['kind']=='sfx' else bytes(6)
            self.assertEqual(data[offset+i*6:offset+i*6+6],expected)

if __name__=='__main__':unittest.main()
