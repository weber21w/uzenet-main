"""Audit the actual link and replay the byte-identical, untuned assembly import."""
from pathlib import Path
import argparse,hashlib,json,re,shlex,subprocess
parser=argparse.ArgumentParser();parser.add_argument('--build',type=int,default=55);parser.add_argument('--baseline-spi-object',type=Path);parser.add_argument('--baseline-mix-source',type=Path);parser.add_argument('--baseline-render-directory',type=Path);parser.add_argument('--baseline-support-source',type=Path);parser.add_argument('--baseline-blit-source',type=Path);parser.add_argument('--baseline-native-source',action='append',default=[],metavar='OBJECT=SOURCE');parser.add_argument('--exclude-native-object',action='append',default=[]);parser.add_argument('--output',type=Path);options=parser.parse_args()
root=Path(__file__).resolve().parents[1];build=root/'default';out=(options.output or root/f'tests/build/assembly{options.build}-audit').resolve();out.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def run(args,**kw):return subprocess.check_output([str(v) for v in args],text=True,**kw)
log=(root/f'tests/build/assembly{options.build}-build.log').read_text()
commands=[l for l in log.splitlines() if 'avr-gcc ' in l]
assert not any(re.search(r'\s[^\s]*\.c\s',l) for l in commands), 'A C source was compiled'
link=next(l for l in reversed(commands) if ' -o JumpnBump.elf' in l)
args=shlex.split(link);assert '-flto' not in args
objects=[v for v in args if v.endswith('.o')]
assert all(v not in objects for v in ['JumpnBump.o','rcproam_spivram_mode.o','videoModeRcProAm.o','JnbAudio.o','uzeboxCore.o','JnbUzeNet.o','jnb_bootfs.o','jnb_diskio.o'])
assert {'asm_game.o','asm_mode.o','asm_video.o','asm_audio.o','asm_support.o'}<=set(objects)
for name in objects:
 assert '.gnu.lto_' not in run(['avr-objdump','-h',build/name]), name
baseline=root/'tests/build/assembly55-reference54'
manifest=json.loads((root/'assembly/BASELINE.json').read_text())
assert sha(baseline/'audio.s')==manifest['units']['audio']['imported_assembly_sha256']
for unit in ['game','audio']:
 source=(options.baseline_render_directory/'game.s' if options.baseline_render_directory else root/'assembly/game.s') if unit=='game' else baseline/'audio.s'
 run(['avr-gcc','-mmcu=atmega644','-x','assembler','-Wa,--defsym=JNB_ROM_BUILD=54','-c',source,'-o',out/(unit+'.o')])
replay=out/'baseline54.elf'
args=[str(out/'game.o') if a=='asm_game.o' else str(out/'audio.o') if a=='asm_audio.o' else '-Wl,-Map='+str(out/'baseline54.map') if a.startswith('-Wl,-Map=') else str(replay) if a=='JumpnBump.elf' else a for a in args]
assert all(name in objects for name in options.exclude_native_object)
args=[a for a in args if a not in options.exclude_native_object]
if options.baseline_support_source:
 run(['avr-gcc','-mmcu=atmega644','-x','assembler','-c',options.baseline_support_source.resolve(),'-o',out/'support.o'])
 args=[str(out/'support.o') if a=='asm_support.o' else a for a in args]
if options.baseline_spi_object:
 args=[str(options.baseline_spi_object.resolve()) if a=='spiram.o' else a for a in args]
if options.baseline_mix_source:
 run(['avr-gcc','-mmcu=atmega644','-x','assembler-with-cpp','-c',options.baseline_mix_source.resolve(),'-o',out/'mix.o'])
 args=[str(out/'mix.o') if a=='jnb_mix.o' else a for a in args]
replacements=[]
if options.baseline_render_directory:
 replacements.extend((obj,options.baseline_render_directory/name) for obj,name in [('m18_hot.o','m18_hot.s'),('m18_dispatch.o','m18_dispatch.s'),('m18_frame.o','m18_frame.S')])
if options.baseline_blit_source:
 replacements.append(('m18_blit.o',options.baseline_blit_source))
for override in options.baseline_native_source:
 obj,source=override.split('=',1)
 assert obj in objects and Path(source).is_file(),'Unknown baseline object/source: '+override
 replacements.append((obj,Path(source)))
if replacements:
 for obj,source in replacements:
  compile_args=next(a for c in reversed(commands) if '-c' in (a:=shlex.split(c)) and '-o' in a and a[a.index('-o')+1]==obj)
  source_index=next(i for i,a in enumerate(compile_args) if not a.startswith('-') and a.lower().endswith('.s'))
  compile_args[source_index]=str(source.resolve())
  compile_args.append('-I'+str(root/'videoModeRcProAm'))
  compile_args.append('-I'+str(root/'gameplay'))
  # Replays must not overwrite the production dependency files.
  for flag in ['-MF','-MT']:
   if flag in compile_args:
    i=compile_args.index(flag);del compile_args[i:i+2]
  compile_args=[a for a in compile_args if a not in ['-MD','-MP']]
  target=out/obj;compile_args[compile_args.index('-o')+1]=str(target)
  run(compile_args,cwd=build)
  args=[str(target) if a==obj else a for a in args]
run(args,cwd=build)
for name,elf in [('replay',replay),('reference',baseline/'JumpnBump.elf')]:
 run(['avr-objcopy','-O','binary','-R','.eeprom',elf,out/(name+'.bin')])
assert (out/'replay.bin').read_bytes()==(out/'reference.bin').read_bytes(), 'Assembly import changed the original flash image'
configuration=manifest['configuration']
bad=subprocess.run(['python3',root/'tools/check_assembly_profile.py','--configuration',configuration+' -DUNSUPPORTED_PROFILE=1'],capture_output=True,text=True)
assert bad.returncode!=0
report={'passed':True,'production_c_compile_commands':0,'production_link_lto':False,'linked_native_assembly_objects':objects,'linked_objects':len(objects),'lto_bytecode_objects':0,'untuned_import_flash_byte_identical_to_build54':True,'baseline_flash_sha256':sha(out/'reference.bin'),'baseline_rom_sha256':sha(baseline/'JUMPNBMP.UZE'),'candidate_rom_sha256':sha(build/'JUMPNBMP.UZE'),'unsupported_profile_rejected':True,'scope':'All project code is assembled from native assembly. Existing AVR startup/arithmetic/memory runtime archives remain. Imported routines are compiler-derived; only documented hand edits add optimizations.'}
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS native-only production link, no C frontend or LTO bytecode; original assembly import reproduces complete build-54 flash:',len(objects),'objects')
