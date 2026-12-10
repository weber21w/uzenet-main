"""Reject bundles that quietly omit features on the smaller module."""
import copy
from pathlib import Path
import sys
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from build_uzenet_dependency import validate_profile_parity,PARITY_FIELDS


class ProfileTest(unittest.TestCase):
    def setUp(self):
        self.primary={k:True for k in PARITY_FIELDS}
        self.primary.update(firmware_ota_enabled=True,
            command_families={'WIFI':'y','MQTT':'y','WPS':'y'},
            tls_configuration={'CONFIG_MBEDTLS_V3':'y','CONFIG_MBEDTLS_SSL_KEEP_PEER_CERTIFICATE':'n'})
        self.small=copy.deepcopy(self.primary);self.small['firmware_ota_enabled']=False

    def test_ota_is_the_only_feature_difference(self):
        validate_profile_parity(self.primary,self.small)
        for field in PARITY_FIELDS:
            bad=copy.deepcopy(self.small);bad[field]=None
            with self.assertRaises(ValueError,msg=field):validate_profile_parity(self.primary,bad)

    def test_ota_policy_is_explicit(self):
        bad=copy.deepcopy(self.small);bad['firmware_ota_enabled']=True
        with self.assertRaises(ValueError):validate_profile_parity(self.primary,bad)
        bad=copy.deepcopy(self.primary);bad['firmware_ota_enabled']=False
        with self.assertRaises(ValueError):validate_profile_parity(bad,self.small)


if __name__=='__main__':unittest.main()
