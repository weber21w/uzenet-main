"""Command ABI migration: unchanged old bytes, explicit ground/air variants."""
import hashlib,struct,unittest
from pathlib import Path
from psx_assets import Disc
from source_moves import recover,runtime_programs

class CommandPrograms(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        root=Path(__file__).resolve().parents[1];d=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')))
        cls.programs,cls.data=runtime_programs(recover(d.get('MK3.EXE')));d.file.close()
    def test_existing_command_fields_match_the_verified_pre_migration_bank(self):
        old=[]
        for program in self.programs[:4]: # Sektor's records follow, unchanged rows first.
            rows=[r for r in program if r['name']!='subzero-clone']
            for r in rows:
                old.append(struct.pack('<4H3B',*[r[k] for k in ('history','mask','legal','trigger','window','result','flags')]))
            old.extend([bytes(11)]*(6-len(rows)))
        prefix=b''.join(old)
        self.assertEqual(hashlib.sha256(prefix).hexdigest(),'ce766aecd31a7231dd1bb32c1dad01105826eace85b82a0606538dea5510e585')
    def test_named_specials_retain_their_native_runtime_variants(self):
        expected={'kano-charge-release':[0,0],'kano-swipe':[12,12],'kano-knife':[0,0],
            'subzero-slide':[0,0],'subzero-clone':[16,16],'subzero-sky-on':[17,17],'subzero-sky-behind':[18,18],
            'subzero-sky-front':[19,19],'subzero-ice':[0,0],
            'sonya-bike':[13,13],'sonya-ring':[0,0],'sonya-leg-grab':[14,14],'sonya-square':[0,0],
            'liu-bicycle-kick':[15,15],'liu-fireball':[0,16],'liu-low-fireball':[12,12],'liu-flying-kick':[0,0],
            'sektor-homing-rocket':[1,1],'sektor-rocket':[0,0],'sektor-teleport':[0,0],
            'cyrax-net':[0,0],'cyrax-teleport':[0,0],'cyrax-bomb-full':[14,14],'cyrax-bomb-mid':[13,13],
            'cyrax-air-grab':[20,20],
            'stryker-baton-trip':[0,0],'stryker-low-grenade':[0,0],'stryker-high-grenade':[1,1],'stryker-baton-toss':[14,14],
            'smoke-spear':[0,0],'smoke-teleport':[0,0],'smoke-inviso':[12,12]}
        self.assertEqual({r['name']:r['kind'] for program in self.programs for r in program},expected)
    def test_record_stride_and_terminators_keep_fighters_separate(self):
        self.assertEqual(len(self.data),8*78)
        for slot,program in enumerate(self.programs):
            for n in range(6):
                record=self.data[slot*78+n*13:slot*78+(n+1)*13]
                if n<len(program):
                    self.assertEqual(list(record[11:13]),program[n]['kind'])
                    self.assertEqual(record[9],program[n]['result'])
                else:self.assertEqual(record,bytes(13))

if __name__=='__main__':unittest.main()
