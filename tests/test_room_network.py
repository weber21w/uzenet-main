import importlib.util
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("room_network", ROOT / "configure-room-network.py")
network = importlib.util.module_from_spec(spec)
spec.loader.exec_module(network)


class RoomNetworkTests(unittest.TestCase):
    def choose(self, responses=("54.91.103.195", "54.91.103.195"), dns=("54.91.103.195",)):
        answers = iter(responses)
        return network.choose("", "auto", "uzenet.us", lambda _: next(answers), lambda _: set(dns))

    def test_public_discovery(self):
        self.assertEqual(self.choose()[0], "54.91.103.195")

    def test_refuse_unsafe_discovery(self):
        for replies, dns in [(("172.26.3.228",)*2, ("172.26.3.228",)),
                             (("54.91.103.195", "1.1.1.1"), ("54.91.103.195",)),
                             (("54.91.103.195",)*2, ("1.1.1.1",)),
                             (("<html>error</html>",)*2, ()),
                             (("::1",)*2, ())]:
            with self.subTest(replies=replies, dns=dns), self.assertRaises(ValueError):
                self.choose(replies, dns)

    def test_existing_and_explicit_do_not_need_network(self):
        def fail(*args): raise AssertionError("Network should not be used")
        for override, expected in [("auto", "54.91.103.195"), ("1.1.1.1", "1.1.1.1")]:
            self.assertEqual(network.choose("UZENET_UN_RELAY_IPV4=54.91.103.195\n",
                             override, "uzenet.us", fail, fail)[0], expected)
        with self.assertRaises(ValueError):
            network.choose("UZENET_UN_RELAY_IPV4=invalid", "auto", "uzenet.us", fail, fail)

    def test_failure_preserves_file_and_atomic_update(self):
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp) / "room.env"
            p.write_text("# retained\nOTHER=1\n")
            before = p.read_bytes()
            with patch.object(network, "choose", side_effect=OSError("offline")):
                with self.assertRaises(OSError): network.configure(p, "uzenet.us")
            self.assertEqual(p.read_bytes(), before)
            network.configure(p, "uzenet.us", "54.91.103.195", dry_run=True)
            self.assertEqual(p.read_bytes(), before)
            network.configure(p, "uzenet.us", "54.91.103.195")
            self.assertEqual(p.read_text(), "# retained\nOTHER=1\nUZENET_UN_RELAY_IPV4=54.91.103.195\n")
            before = p.read_bytes()
            network.configure(p, "uzenet.us")
            self.assertEqual(p.read_bytes(), before)


if __name__ == "__main__": unittest.main()
