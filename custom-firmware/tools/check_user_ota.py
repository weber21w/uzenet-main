"""Preprocess the actual pinned user commands with OTA on/off, never flash."""
import argparse
from pathlib import Path
import subprocess
import tempfile
from user_ota_overlay import patch_user_ota, patch_ciupdate_ota

p=argparse.ArgumentParser();p.add_argument('checkout',type=Path);args=p.parse_args()
relative='components/at/src/at_user_cmd.c'
original=subprocess.check_output(['git','-C',str(args.checkout),'show','HEAD:'+relative],text=True)
updated=patch_user_ota(original)
assert (args.checkout/relative).read_text().replace('\r\n','\n')==updated
ci_rel='components/at/src/at_ota_cmd.c'
ci_orig=subprocess.check_output(['git','-C',str(args.checkout),'show','HEAD:'+ci_rel],text=True)
ci_upd=patch_ciupdate_ota(ci_orig)
assert (args.checkout/ci_rel).read_text().replace('\r\n','\n')==ci_upd
with tempfile.TemporaryDirectory(prefix='un-user-ota-') as directory:
    root=Path(directory)
    headers=('freertos/FreeRTOS.h','freertos/task.h','freertos/semphr.h',
             'freertos/event_groups.h','freertos/timers.h','driver/gpio.h',
             'esp_http_client.h','esp_https_ota.h','esp_at_core.h','esp_at.h',
             'esp_ota_ops.h','esp_partition.h','esp_netif.h','esp_tls.h',
             'esp_log.h','esp_system.h','esp_wifi.h','lwip/sockets.h',
             'lwip/dns.h','lwip/netdb.h','lwip/err.h','lwip/sys.h',
             'at_ota.h','at_ota_token.h')
    for header in headers:
        path=root/header;path.parent.mkdir(parents=True,exist_ok=True);path.write_text('')
    def preprocess(text,ota,coproc=False):
        path=root/'user.c';path.write_text(text)
        return subprocess.check_output(['cc','-E','-P','-I'+str(root),
            '-DCONFIG_AT_USER_COMMAND_SUPPORT=1','-DCONFIG_AT_USERWKMCU_COMMAND_SUPPORT=1',
            *(['-DCONFIG_AT_OTA_SUPPORT=1'] if ota else []),
            *(['-DCONFIG_UN_COPROC=1'] if coproc else []),str(path)],text=True)
    on=preprocess(updated,True);off=preprocess(updated,False);cp=preprocess(updated,True,coproc=True)
    for token in ('at_setup_cmd_userota','esp_https_ota','_http_event_handler',
                  's_user_ota_total_size','"+USEROTA"','un_user_ota_timeout_ms',
                  'un_user_ota_net_guard','timeout_ms'):
        assert token in on and token not in off,token
    assert 'at_setup_cmd_userota' in cp and 'un_user_ota_exec' in cp and 'un_user_ota_net_guard' in cp
    assert 'esp_https_ota' not in cp and '_http_event_handler' not in cp
    for token in ('"+USERRAM"','"+USERWKMCUCFG"','"+USERMCUSLEEP"','at_setup_cmd_userram','at_setup_cmd_usermcusleep'):
        assert token in on and token in off,token
    ci_std=preprocess(ci_upd,True,coproc=False);ci_cp=preprocess(ci_upd,True,coproc=True)
    assert '"+CIUPDATE"' in ci_std and 'esp_at_ota_cmd_regist' in ci_std
    assert '"+CIUPDATE"' not in ci_cp and 'esp_at_ota_cmd_regist' in ci_cp and 'return true;' in ci_cp
print('PASS: actual SDK USEROTA follows OTA switch with 20s timeout + TCP_WND guard hooks (lean un_user_ota_exec on --coproc); AT+CIUPDATE elided on --coproc')
