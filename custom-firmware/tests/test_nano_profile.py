"""Shared AT selection must retain UzeNet, modern TLS and RF diagnostics."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from nano_profile import configure,validate,DISABLED,REQUIRED,REMOVED_REGISTRATIONS


def values(text):
    return dict(line.split('=',1) for line in text.splitlines() if line.startswith('CONFIG_') and '=' in line)


class ServicesTest(unittest.TestCase):
    def setUp(self):
        self.full='\n'.join('CONFIG_'+key+'=y' for key in (*REQUIRED,*DISABLED))+'\nCONFIG_TEST_UNRELATED=42\n'
        self.reduced=configure(self.full,True)

    def test_switch_both_directions_and_keep_other_options(self):
        reduced=values(self.reduced)
        for key in DISABLED:self.assertNotIn('CONFIG_'+key,reduced)
        for key in REQUIRED:self.assertEqual(reduced['CONFIG_'+key],'y')
        self.assertEqual(reduced['CONFIG_TEST_UNRELATED'],'42')
        self.assertEqual(configure(self.reduced,True),self.reduced)
        restored=values(configure(self.reduced,False))
        self.assertEqual(restored,values(self.full))

    def test_package_flags_and_omitted_registrations(self):
        reduced=values(self.reduced);full=values(configure(self.reduced,False))
        validate(reduced,{'esp_at_fact_cmd_regist'},True)
        validate(full,set(REMOVED_REGISTRATIONS)|{'esp_at_fact_cmd_regist'},False)
        with self.assertRaises(ValueError):validate(full,{'esp_at_fact_cmd_regist'},False)
        with self.assertRaises(ValueError):validate(reduced,set(),False)
        with self.assertRaises(ValueError):validate(full,set(),True)
        with self.assertRaises(ValueError):validate(reduced,set(),True)
        for name in REMOVED_REGISTRATIONS:
            with self.assertRaises(ValueError,msg=name):validate(reduced,{name,'esp_at_fact_cmd_regist'},True)

    def test_mandatory_tls_game_and_diagnostic_features(self):
        good=values(self.reduced)
        for key in REQUIRED:
            bad=good.copy();del bad['CONFIG_'+key]
            with self.assertRaises(ValueError,msg=key):validate(bad,{'esp_at_fact_cmd_regist'},True)
        bad=good.copy();bad['CONFIG_AT_MQTT_COMMAND_SUPPORT']='y'
        with self.assertRaises(ValueError):validate(bad,set(),True)
        # Only the explicit Radio-only benchmark may omit the game relay.
        bad=good.copy();del bad['CONFIG_UN_RELAY']
        validate(bad,{'esp_at_fact_cmd_regist'},True,require_game=False)

    def test_build_firmware_preserves_lwip_loopback(self):
        # libesp8266_at_core at_ipCmd.c.obj binds 127.0.0.1:334 in at_create_local_socket()
        # and uses lwip_sendto("127.0.0.1:334") for every AT+CIP* socket wakeup.
        build_py=(Path(__file__).resolve().parents[1]/'tools/build_firmware.py').read_text()
        self.assertNotIn('# CONFIG_LWIP_NETIF_LOOPBACK is not set',build_py)
        self.assertNotIn("'CONFIG_LWIP_NETIF_LOOPBACK'",build_py)


if __name__=='__main__':unittest.main()
