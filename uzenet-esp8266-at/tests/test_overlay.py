#!/usr/bin/env python3
from pathlib import Path
import subprocess,tempfile,textwrap
root=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as td:
    sdk=Path(td)/'sdk'
    user=sdk/'examples/at/user'
    user.mkdir(parents=True)
    (user/'user_main.c').write_text(textwrap.dedent('''\
        #include "osapi.h"
        #include "at_custom.h"
        #include "user_interface.h"
        at_funcationType at_custom_cmd[] = {
            {"+TEST",5,0,0,0,0}
        };
        static const partition_item_t at_partition_table[] = {
            { SYSTEM_PARTITION_AT_PARAMETER, 0xfd000, 0x3000},
        };
        static const partition_item_t at_partition_table2[] = {
            { SYSTEM_PARTITION_AT_PARAMETER, 0xfd000, 0x3000},
        };
        void user_init(void){
            at_cmd_array_regist(&at_custom_cmd[0], sizeof(at_custom_cmd)/sizeof(at_custom_cmd[0]));
        }
    '''))
    subprocess.check_call(['python3',str(root/'apply_overlay.py'),str(sdk)])
    text=(user/'user_main.c').read_text()
    assert text.count('SYSTEM_PARTITION_CUSTOMER_BEGIN')==2
    assert 'UZENET_AT_COMMAND_ENTRY' in text
    assert 'UzenetAutoLinkInit();' in text
    assert (user/'uzenet_autolink.c').exists()
    first=text
    # Reapply: structural edits must not duplicate, implementation must refresh.
    (user/'uzenet_autolink.c').write_text('stale')
    subprocess.check_call(['python3',str(root/'apply_overlay.py'),str(sdk)])
    text2=(user/'user_main.c').read_text()
    assert text2==first
    assert (user/'uzenet_autolink.c').read_text()!='stale'
    assert text2.count('UZENET_AT_COMMAND_ENTRY')==1
    assert text2.count('UzenetAutoLinkInit();')==1
print('PASS: AT 1.7 UzeNet auto-link overlay is idempotent and refreshes source')
