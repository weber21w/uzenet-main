"""Shared reduced AT service set; preserve all UzeNet and TLS functionality."""

DISABLED=('AT_MQTT_COMMAND_SUPPORT','AT_MDNS_COMMAND_SUPPORT',
          'AT_WPS_COMMAND_SUPPORT','AT_SMARTCONFIG_COMMAND_SUPPORT')
REQUIRED=('UN_ENABLE','UN_RELAY','UN_SMALL_ALLOC','AT_ENABLE','AT_BASE_ON_UART',
          'AT_BASE_COMMAND_SUPPORT','AT_USER_COMMAND_SUPPORT','AT_WIFI_COMMAND_SUPPORT',
          'AT_NET_COMMAND_SUPPORT','AT_PING_COMMAND_SUPPORT','AT_SIGNALING_COMMAND_SUPPORT',
          'LWIP_NETIF_LOOPBACK',
          'MBEDTLS_V3','AT_SSL_CLIENT_SERVER_AUTH_CLIENT','AT_SSL_CLIENT_CLIENT_AUTH_SERVER')
REMOVED_REGISTRATIONS=('esp_at_mqtt_cmd_regist','esp_at_mdns_cmd_regist',
                       'esp_at_wps_cmd_regist','esp_at_smartconfig_cmd_regist')


def configure(text, reduced):
    keys=('UN_NANO',*DISABLED)
    lines=[line for line in text.splitlines() if not any(
        line.startswith('CONFIG_'+key+'=') or line.startswith('# CONFIG_'+key+' ')
        for key in keys)]
    lines.append('CONFIG_UN_NANO=y' if reduced else '# CONFIG_UN_NANO is not set')
    lines.extend('# CONFIG_'+key+' is not set' if reduced else 'CONFIG_'+key+'=y'
                 for key in DISABLED)
    return '\n'.join(lines)+'\n'


def validate(config, names, reduced, *, require_game=True):
    if (config.get('CONFIG_UN_NANO')=='y')!=reduced:
        raise ValueError('AT service profile requires the matching package flag')
    for key in REQUIRED:
        if key=='UN_RELAY' and not require_game:continue
        if key=='AT_SIGNALING_COMMAND_SUPPORT' and config.get('CONFIG_UN_COPROC')=='y':continue
        if config.get('CONFIG_'+key)!='y':raise ValueError('UzeNet firmware must retain '+key)
    for key in DISABLED:
        if (config.get('CONFIG_'+key)=='y')==reduced:
            raise ValueError('Unexpected AT service selection: '+key)
    if config.get('CONFIG_UN_COPROC')!='y' and 'esp_at_fact_cmd_regist' not in names:
        raise ValueError('RF factory-test registration is missing')
    if reduced and set(REMOVED_REGISTRATIONS)&names:
        raise ValueError('Omitted AT service is still linked')
    if not reduced and not set(REMOVED_REGISTRATIONS)<=names:
        raise ValueError('Full AT comparison is missing a service registration')
