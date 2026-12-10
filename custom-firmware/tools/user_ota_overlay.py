"""Make the SDK's USEROTA engine obey the same OTA switch as CIUPDATE.

The pinned AT source registers USEROTA independently of AT_OTA_SUPPORT, keeping
an HTTP download/flash engine in single-slot builds where it cannot be used.
Every non-OTA user command and the OTA-enabled source body remain unchanged.
"""


def patch_user_ota(source):
    source=source.replace('\r\n','\n')
    includes='#include "esp_http_client.h"\n#include "esp_https_ota.h"'
    globals=('static int32_t s_user_ota_total_size = 0;\n'
             'static int32_t s_user_ota_recv_size = 0;\n'
             'static bool s_user_ota_is_chunked = true;')
    registration='    {"+USEROTA", NULL, NULL, at_setup_cmd_userota, NULL},'
    for fragment in (includes,globals,registration):
        if source.count(fragment)!=1:raise ValueError('Unexpected pinned USEROTA source')
        source=source.replace(fragment,'#ifdef CONFIG_AT_OTA_SUPPORT\n'+fragment+'\n#endif')
    start=source.index('static esp_err_t _http_event_handler(')
    end=source.index('#ifdef CONFIG_AT_USERWKMCU_COMMAND_SUPPORT\nvoid at_set_mcu_state_if_sleep(',start)
    source=source[:start]+'#ifdef CONFIG_AT_OTA_SUPPORT\n'+source[start:end]+'#endif\n\n'+source[end:]
    return source
