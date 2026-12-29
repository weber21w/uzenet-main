"""Test the AT 1.7 _CUR/_DEF command names and the AT+RESTORE baud without hardware."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
source=(root/'firmware/un_saved_link.inc').read_text()
start=source.index('void __real_at_nvm_restore(void);')
wrap=source[start:source.index('#endif',start)]
with tempfile.TemporaryDirectory(prefix='un-at17-') as directory:
    for flags in (['-Os'],['-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie']):
        for name in ('test_at17','test_restore_baud'):
            target=Path(directory)/name
            (Path(directory)/'restore_wrap.inc').write_text(wrap)
            subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror',*flags,'-DUN_AT17_HOST_TEST=1',
                            '-I'+directory,'-I'+str(root/'include'),'-I'+str(root/'firmware'),
                            str(root/'tests'/(name+'.c')),'-o',str(target)],check=True)
            subprocess.run([str(target)],check=True)
