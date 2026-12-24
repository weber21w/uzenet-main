"""Keep actual preprocessed menus/actions aligned in every optional build mode."""
from pathlib import Path
import ast,re,subprocess,tempfile
ROOT=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as folder:
 work=Path(folder);(work/'network_ota_test_config.h').write_text('/* preprocessing fixture */\n')
 for lan in (0,1):
  for ota in (0,1):
   args=['cc','-E','-P','-I'+str(ROOT/'tests/fake'),'-I'+str(ROOT),'-I'+folder,'-DUNTOOL_LAN_TERMINAL='+str(lan)]
   if ota:args+=['-DUNTOOL_NETWORK_OTA_TEST']
   output=subprocess.check_output(args+[str(ROOT/'UNTool.c')],text=True)
   menu=output[output.index('static const char menu_labels[]'):]
   def strings(name):
    block=re.search(r'\b'+name+r'\[\]\s*=\s*((?:"(?:\\.|[^"\\])*"\s*)+);',menu,re.S).group(1)
    return ''.join(ast.literal_eval(s) for s in re.findall(r'"(?:\\.|[^"\\])*"',block)).rstrip('\0').split('\0')
   labels=strings('menu_labels');descriptions=strings('menu_descriptions')
   actions=[int(n) for n in re.search(r'actions\[\]\s*=\s*\{([^}]+)\}',output,re.S).group(1).split(',') if n.strip()]
   assert len(labels)==len(descriptions)==len(actions)==32+lan+ota
   assert actions[labels.index('Test SPI RAM')]==31
   assert actions[labels.index('Import SSL.CRT from SD')]==32
   assert [actions[labels.index(n)] for n in ('Save ESP flash to SD','Restore ESP flash/SD','Restore Espressif FW')]==[33,34,35]
   assert actions[labels.index('Update UzeNet FW')]==22
   assert actions[labels.index('BL6 privacy / shell')]==36
   assert ('LAN UART terminal' in labels)==bool(lan)
   assert (27 in actions)==bool(lan)
   assert labels.index('Request Remote Help')==len(labels)-1 and actions[-1]==26
   if lan:assert actions[labels.index('LAN UART terminal')]==27
   if ota:assert actions[labels.index('Network ESP OTA test')]==25
   assert ('case 27:' in output)==bool(lan)
   bounds=[int(eval(n.strip())) for n in re.search(r'cat_bounds\[\d+\]\s*=\s*\{([^}]+)\}',output,re.S).group(1).split(',') if n.strip()]
   assert bounds[0]==1 and bounds[-1]==len(labels) and bounds==sorted(bounds)
 # Flag stamps must change only when configuration changes, without clean builds.
 stamp=work/'flags'
 def update(value):subprocess.run(['python3',str(ROOT/'tools/build_mode_stamp.py'),str(stamp),'',value],check=True)
 update('0');old=stamp.stat().st_mtime_ns;update('0');assert stamp.stat().st_mtime_ns==old
 update('1');assert stamp.read_text().endswith('lan-terminal=1\n')
 update('0');assert stamp.read_text().endswith('lan-terminal=0\n')
print('PASS: LAN on/off with network OTA on/off keeps actual menu labels, descriptions, action IDs and counters aligned; build stamps toggle without cleaning')
