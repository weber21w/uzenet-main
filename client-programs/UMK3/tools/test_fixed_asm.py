"""Actual AVR links: C calls shrink, fixed code and internal branches cannot."""
import shutil,subprocess,tempfile,unittest,struct
from pathlib import Path
from fixed_asm import Elf,protect,guard,verify

@unittest.skipUnless(shutil.which('avr-gcc'),'AVR toolchain required')
class FixedAssembly(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory();cls.root=Path(cls.tmp.name)
        def tool(name,*args):
            return subprocess.check_output([name,*map(str,args)],stderr=subprocess.STDOUT,text=True)
        cls.tool=staticmethod(tool)
        source='''.section .text.fixed,"ax",@progbits
.global entry
entry:
 call c_entry
 rjmp after
 nop
after:
 ldi r24,lo8(entry)
 ldi r25,hi8(entry)
.rept 2050
 nop
.endr
 ret
'''
        fixed,count=protect(source);assert count==1
        (cls.root/'plain.s').write_text(source);(cls.root/'fixed.s').write_text(fixed)
        (cls.root/'code.c').write_text('volatile unsigned char sink; __attribute__((noinline)) void callee(void){sink++;} void c_entry(void){callee();sink++;}')
        for n in ['plain','fixed']:tool('avr-gcc','-mmcu=atmega644','-x','assembler','-c',cls.root/(n+'.s'),'-o',cls.root/(n+'.o'))
        tool('avr-gcc','-mmcu=atmega644','-Os','-c',cls.root/'code.c','-o',cls.root/'code.o')
        guard(tool,cls.root/'fixed.o','fixture');guard(tool,cls.root/'fixed.o','fixture')
        for n,obj,extra in [('original','plain',[]),('unrelaxed','fixed',[]),('relaxed','fixed',['-Wl,--relax,--no-call-ret-replacement'])]:
            tool('avr-gcc','-mmcu=atmega644','-nostartfiles','-Wl,--entry=entry',*extra,cls.root/(obj+'.o'),cls.root/'code.o','-o',cls.root/(n+'.elf'))
            tool('avr-objcopy','-O','binary',cls.root/(n+'.elf'),cls.root/(n+'.bin'))
        cls.objects=[(cls.root/'fixed.o','fixture')]
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def test_word_encodings_match_original_before_relaxation(self):
        self.assertEqual((self.root/'original.bin').read_bytes(),(self.root/'unrelaxed.bin').read_bytes())
    def test_c_calls_shrink_without_changing_assembly(self):
        self.assertLess((self.root/'relaxed.bin').stat().st_size,(self.root/'unrelaxed.bin').stat().st_size)
        r=verify(self.objects,self.root/'unrelaxed.elf',self.root/'relaxed.elf');self.assertTrue(r['passed']);self.assertGreater(r['assembly_bytes'],4100)
    def corrupt(self,offset,value):
        e=Elf(self.root/'relaxed.elf');b=bytearray(e.data);address=e.symbols['entry']['value']+offset
        for s in e.sections:
            if s['name']=='.text':b[s['offset']+address-s['address']]^=value;break
        target=self.root/'bad.elf';target.write_bytes(b);return target
    def test_guard_rejects_absolute_call_opcode_change(self):
        with self.assertRaisesRegex(AssertionError,'Assembly instruction changed'):
            verify(self.objects,self.root/'unrelaxed.elf',self.corrupt(0,2))
    def test_guard_rejects_internal_relative_branch_target_change(self):
        with self.assertRaisesRegex(AssertionError,'Assembly instruction changed'):
            verify(self.objects,self.root/'unrelaxed.elf',self.corrupt(4,1))
    def test_guard_rejects_section_length_change(self):
        e=Elf(self.root/'relaxed.elf');b=bytearray(e.data)
        for s in e.sections:
            if s['type']!=2:continue
            strings=e.content(e.sections[s['link']])
            for p in range(s['offset'],s['offset']+s['size'],s['entry_size']):
                name,value=struct.unpack_from('<II',b,p)
                if e.string(strings,name).startswith('__fixed_fixture_') and e.string(strings,name).endswith('_end'):
                    struct.pack_into('<I',b,p+4,value+2)
        target=self.root/'bad-length.elf';target.write_bytes(b)
        with self.assertRaisesRegex(AssertionError,'Assembly section resized'):
            verify(self.objects,self.root/'unrelaxed.elf',target)

if __name__=='__main__':unittest.main()
