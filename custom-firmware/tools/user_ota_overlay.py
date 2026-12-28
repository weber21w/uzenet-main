"""Make the SDK's USEROTA engine obey the same OTA switch as CIUPDATE and harden timeout/window.

The pinned AT source registers USEROTA independently of AT_OTA_SUPPORT, keeping
an HTTP download/flash engine in single-slot builds where it cannot be used.
When OTA is enabled, we also inject weak runtime hooks so AT+USEROTA uses a
resilient 20 s default read timeout (surviving esp_ota_begin's ~10 s full
partition erase) and temporarily clamps lwIP TCP_WND to 2880 B (2 MSS) so even
unpaced HTTP servers never overflow ESP8266's Wi-Fi RX buffer during flash writes.
"""


def patch_user_ota(source):
    source=source.replace('\r\n','\n')
    includes='#include "esp_http_client.h"\n#include "esp_https_ota.h"'
    globals=('static int32_t s_user_ota_total_size = 0;\n'
             'static int32_t s_user_ota_recv_size = 0;\n'
             'static bool s_user_ota_is_chunked = true;')
    registration='    {"+USEROTA", NULL, NULL, at_setup_cmd_userota, NULL},'
    for fragment in (includes,globals):
        if source.count(fragment)!=1:raise ValueError('Unexpected pinned USEROTA source')
        source=source.replace(fragment,'#if defined(CONFIG_AT_OTA_SUPPORT) && !defined(CONFIG_UN_COPROC)\n'+fragment+'\n#endif')
    if source.count(registration)!=1:raise ValueError('Unexpected pinned USEROTA registration')
    source=source.replace(registration,'#ifdef CONFIG_AT_OTA_SUPPORT\n'+registration+'\n#endif')
    ota_call=('    s_user_ota_total_size = 0;\n'
              '    s_user_ota_recv_size = 0;\n'
              '    s_user_ota_is_chunked = true;\n\n'
              '    esp_http_client_config_t config = {\n'
              '        .url = (const char*)url,\n'
              '        .event_handler = _http_event_handler,\n'
              '        .buffer_size = 2048,\n'
              '    };\n\n'
              '    esp_err_t ret = esp_https_ota(&config);')
    ota_hardened=('    extern void un_user_ota_net_guard(int enter) __attribute__((weak));\n'
                  '    if (un_user_ota_net_guard) un_user_ota_net_guard(1);\n'
                  '#ifdef CONFIG_UN_COPROC\n'
                  '    extern esp_err_t un_user_ota_exec(const char *url);\n'
                  '    esp_err_t ret = un_user_ota_exec((const char *)url);\n'
                  '#else\n'
                  '    s_user_ota_total_size = 0;\n'
                  '    s_user_ota_recv_size = 0;\n'
                  '    s_user_ota_is_chunked = true;\n'
                  '    extern uint16_t un_user_ota_timeout_ms(void) __attribute__((weak));\n'
                  '    esp_http_client_config_t config = {\n'
                  '        .url = (const char*)url,\n'
                  '        .event_handler = _http_event_handler,\n'
                  '        .buffer_size = 2048,\n'
                  '        .timeout_ms = un_user_ota_timeout_ms ? (int)un_user_ota_timeout_ms() : 20000,\n'
                  '    };\n'
                  '    esp_err_t ret = esp_https_ota(&config);\n'
                  '#endif\n'
                  '    if (un_user_ota_net_guard) un_user_ota_net_guard(0);')
    if source.count(ota_call)!=1:raise ValueError('Unexpected pinned USEROTA esp_https_ota call')
    source=source.replace(ota_call,ota_hardened,1)
    start=source.index('static esp_err_t _http_event_handler(')
    ota_fn=source.index('static uint8_t at_setup_cmd_userota(',start)
    end=source.index('#ifdef CONFIG_AT_USERWKMCU_COMMAND_SUPPORT\nvoid at_set_mcu_state_if_sleep(',ota_fn)
    source=(source[:start]+
            '#if defined(CONFIG_AT_OTA_SUPPORT) && !defined(CONFIG_UN_COPROC)\n'+source[start:ota_fn]+'#endif\n\n'+
            '#ifdef CONFIG_AT_OTA_SUPPORT\n'+source[ota_fn:end]+'#endif\n\n'+source[end:])
    return source


def patch_ciupdate_ota(source):
    """Elide Espressif cloud AT+CIUPDATE (iot.espressif.cn) on unified --coproc builds.

    AT+USEROTA (in at_user_cmd.c) remains enabled under CONFIG_AT_OTA_SUPPORT;
    dropping legacy AT+CIUPDATE reclaims ~4.9 KiB flash so CONFIG_UN_VOICE,
    CONFIG_UN_DEFERRED_LINK, and CONFIG_MBEDTLS_ECP_NIST_OPTIM all fit inside
    the 2 MiB dual-OTA 0xE0000 slot. Non-coproc builds keep AT+CIUPDATE unchanged.
    """
    source=source.replace('\r\n','\n')
    source=source.replace('ip_address.u_addr.ip4.addr','ip_2_ip4(&ip_address)->addr')
    source=source.replace('&ip_address.u_addr.ip4','ip_2_ip4(&ip_address)')
    head='#ifdef CONFIG_AT_OTA_SUPPORT\n'
    tail='bool esp_at_ota_cmd_regist(void)\n{\n    return esp_at_custom_cmd_array_regist(at_upgrade_cmd, sizeof(at_upgrade_cmd)/sizeof(at_upgrade_cmd[0]));\n}\n#endif'
    if source.count(head)!=1 or source.count(tail)!=1:
        raise ValueError('Unexpected pinned AT+CIUPDATE source')
    source=source.replace(head,'#if defined(CONFIG_AT_OTA_SUPPORT) && !defined(CONFIG_UN_COPROC)\n',1)
    source=source.replace(tail,
        'bool esp_at_ota_cmd_regist(void)\n{\n    return esp_at_custom_cmd_array_regist(at_upgrade_cmd, sizeof(at_upgrade_cmd)/sizeof(at_upgrade_cmd[0]));\n}\n'
        '#elif defined(CONFIG_AT_OTA_SUPPORT)\n'
        'bool esp_at_ota_cmd_regist(void)\n{\n    return true;\n}\n'
        '#endif',1)
    return source
