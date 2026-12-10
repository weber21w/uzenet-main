"""Preprocess the actual pinned user commands with OTA on/off, never flash."""
import argparse
from pathlib import Path
import re
import subprocess
import tempfile
from user_ota_overlay import patch_user_ota

p=argparse.ArgumentParser();p.add_argument('checkout',type=Path);args=p.parse_args()
relative='components/at/src/at_user_cmd.c'
original=subprocess.check_output(['git','-C',str(args.checkout),'show','HEAD:'+relative],text=True)
updated=patch_user_ota(original)
assert (args.checkout/relative).read_text().replace('\r\n','\n')==updated
with tempfile.TemporaryDirectory(prefix='un-user-ota-') as directory:
    root=Path(directory)
    headers=('freertos/FreeRTOS.h','freertos/task.h','freertos/semphr.h',
             'freertos/event_groups.h','driver/gpio.h','esp_http_client.h',
             'esp_https_ota.h','esp_at_core.h','esp_at.h')
    for header in headers:
        path=root/header;path.parent.mkdir(parents=True,exist_ok=True);path.write_text('')
    def preprocess(text,ota):
        path=root/'user.c';path.write_text(text)
        return subprocess.check_output(['cc','-E','-P','-I'+str(root),
            '-DCONFIG_AT_USER_COMMAND_SUPPORT=1','-DCONFIG_AT_USERWKMCU_COMMAND_SUPPORT=1',
            *(['-DCONFIG_AT_OTA_SUPPORT=1'] if ota else []),str(path)],text=True)
    on=preprocess(updated,True);off=preprocess(updated,False)
    assert re.findall(r'\w+|[^\s]',on)==re.findall(r'\w+|[^\s]',preprocess(original,True)), 'OTA-enabled user commands changed'
    for token in ('at_setup_cmd_userota','esp_https_ota','_http_event_handler','s_user_ota_total_size','"+USEROTA"'):
        assert token in on and token not in off,token
    for token in ('"+USERRAM"','"+USERWKMCUCFG"','"+USERMCUSLEEP"','at_setup_cmd_userram','at_setup_cmd_usermcusleep'):
        assert token in on and token in off,token
print('PASS: actual SDK USEROTA follows OTA switch; OTA-on token-identical, non-OTA user commands retained')
