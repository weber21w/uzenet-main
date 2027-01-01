import json,struct,unittest
from native_picture import asset_dir
from source_native_cpu_run import plan,advance,source_word,cached_word
class NativeCpuRun(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        out=asset_dir();cls.meta=json.loads((out/'run.json').read_text());cls.p=plan(cls.meta)
        a=cls.meta['table']['offset'];cls.table=(out/'MK.DAT').read_bytes()[a:a+800];assert len(cls.table)==800
    def test_existing_human_rows_match_the_script_before_extension(self):
        for slot,script in enumerate(self.meta['fighters']):
            for field in range(1,50):self.assertEqual(struct.unpack_from('<H',self.table,(slot*50+field)*2)[0],source_word(script,field))
    def test_all_native_cycles_and_footstep_flags_through_long_runs(self):
        for slot,script in enumerate(self.meta['fighters']):
            phase=0
            for field in range(1,4097):
                phase=advance(phase,self.p['periods'][slot],self.p['intros'][slot])
                self.assertEqual(cached_word(self.table,self.p['smoke_tail'],slot,phase),source_word(script,field),(slot,field,phase))
    def test_only_six_new_image_bytes_are_needed(self):
        self.assertEqual(self.p['cache_bytes'],6);self.assertEqual(len(self.p['smoke_tail']),6)
        self.assertEqual(self.p['tail_words'],self.meta['fighters'][7]['frames'][9:12])
if __name__=='__main__':unittest.main()
