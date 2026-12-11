import sys
from pathlib import Path
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'server'))
from install_uzenet import adapter_patch,gateway_patch,browser_patch

class IntegrationTests(unittest.TestCase):
    def test_opt_in_dispatch_is_idempotent_and_preserves_games(self):
        before="if __name__=='__main__':\n    args = parser.parse_args()\n    games = {1: Existing()}\n    if args.reversi_server:\n        pass\n"
        after=adapter_patch(before)
        self.assertIn('games = {1: Existing()}',after)
        self.assertIn('games[13] = ChineseCheckersAdapter(args.chinese_checkers_port)',after)
        self.assertEqual(adapter_patch(after),after)
        with self.assertRaises(ValueError):adapter_patch(before.replace('    games = {1: Existing()}','    games[13] = SomeoneElse()'))
    def test_gateway_identity_and_collision(self):
        before="class Gateway:\n    GAMES = {b'EXISTING': (9,20)}\n"
        after=gateway_patch(before);self.assertIn("b'FNCHNCK1': (13, 130)",after)
        self.assertIn("b'EXISTING': (9,20)",after);self.assertEqual(gateway_patch(after),after)
        with self.assertRaises(ValueError):gateway_patch(before.replace('(9,20)','(13,20)'))
    def test_both_browser_identity_paths(self):
        before="fujinet = ['FUJITZEE','FNBACKGM'].includes(id);\nfujinet = ['FUJITZEE','FNBACKGM'].some(test);\n"
        after=browser_patch(before);self.assertEqual(after.count("'FNCHNCK1'"),2)
        self.assertEqual(browser_patch(after),after)

if __name__=='__main__':unittest.main()
