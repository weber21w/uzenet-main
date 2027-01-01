"""Keep actual preprocessed menus/actions aligned in every optional build mode."""
from pathlib import Path
import ast,re,subprocess,tempfile
ROOT=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as folder:
 work=Path(folder);(work/'network_ota_test_config.h').write_text('/* preprocessing fixture */\n')
 for dump,dbg in ((0,1),(1,0),(0,0),(1,1)):
  for ota in (0,1):
   args=['cc','-E','-P','-I'+str(ROOT/'tests/fake'),'-I'+str(ROOT),'-I'+folder,
         '-DUNTOOL_SERIAL_DUMP='+str(dump),'-DUNTOOL_LAN_DEBUG='+str(dbg)]
   if ota:args+=['-DUNTOOL_NETWORK_OTA_TEST']
   output=subprocess.check_output(args+[str(ROOT/'UNTool.c')],text=True)
   menu=output[output.index('static const char menu_labels[]'):]
   def strings(name):
    block=re.search(r'\b'+name+r'\[\]\s*=\s*((?:"(?:\\.|[^"\\])*"\s*)+);',menu,re.S).group(1)
    return ''.join(ast.literal_eval(s) for s in re.findall(r'"(?:\\.|[^"\\])*"',block)).rstrip('\0').split('\0')
   labels=strings('menu_labels');descriptions=strings('menu_descriptions')
   actions=[int(n) for n in re.search(r'actions\[\]\s*=\s*\{([^}]+)\}',output,re.S).group(1).split(',') if n.strip()]
   assert len(labels)==len(descriptions)==len(actions)==34+dbg+ota
   assert actions[labels.index('Import UZENET.CFG')]==38
   assert actions[labels.index('Test SPI RAM')]==31
   assert actions[labels.index('Timezone / clock')]==37
   assert actions[labels.index('Import SSL.CRT from SD')]==32
   assert [actions[labels.index(n)] for n in ('Save ESP flash to SD','Restore ESP flash/SD','Restore Espressif FW')]==[33,34,35]
   assert actions[labels.index('Update UzeNet FW')]==22
   assert actions[labels.index('BL6 privacy / shell')]==36
   assert ('LAN Debug (:6060)' in labels)==bool(dbg)
   assert (27 in actions)==bool(dbg)
   assert labels.index('Request Remote Help')==len(labels)-1 and actions[-1]==26
   if dbg:assert actions[labels.index('LAN Debug (:6060)')]==27
   if ota:assert actions[labels.index('Network ESP OTA test')]==25
   assert ('case 27:' in output)==bool(dbg)
   bounds=[int(eval(n.strip())) for n in re.search(r'cat_bounds\[\d+\]\s*=\s*\{([^}]+)\}',output,re.S).group(1).split(',') if n.strip()]
   assert bounds[0]==1 and bounds[-1]==len(labels) and bounds==sorted(bounds)
 # Flag stamps must change only when configuration changes, without clean builds.
 stamp=work/'flags'
 def update(dump_v,shift_v,dbg_v):
  subprocess.run(['python3',str(ROOT/'tools/build_mode_stamp.py'),str(stamp),'',dump_v,shift_v,dbg_v],check=True)
 update('0','3','1');old=stamp.stat().st_mtime_ns;update('0','3','1');assert stamp.stat().st_mtime_ns==old
 assert 'serial-dump=0\n' in stamp.read_text() and 'lan-debug=1\n' in stamp.read_text()
 update('1','3','0');assert 'serial-dump=1\n' in stamp.read_text() and 'lan-debug=0\n' in stamp.read_text()
 update('0','3','1');assert 'serial-dump=0\n' in stamp.read_text() and 'lan-debug=1\n' in stamp.read_text()
print('PASS: SERIAL_DUMP/LAN_DEBUG/NETWORK_OTA build modes keep menu labels, descriptions, action IDs and stamps aligned')
