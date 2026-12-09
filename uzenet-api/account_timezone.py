"""Account-wide IANA timezone, shared with native services by UID."""
from pathlib import Path
import sys
from zoneinfo import available_timezones

try:
    from uzenet_preferences import PreferenceStore
except ModuleNotFoundError:
    sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "uzenet-common"))
    from uzenet_preferences import PreferenceStore


class AccountTimezones:
    def __init__(self, root):
        self.preferences = PreferenceStore(root)
        self.zones = sorted(available_timezones() - {"localtime", "posixrules"})
        if "UTC" not in self.zones:
            self.zones.append("UTC")

    def get(self, uid):
        zone = self.preferences.get(uid, "account.timezone", "UTC")
        return zone if zone in self.zones else "UTC"

    def set(self, uid, zone):
        if not isinstance(zone, str) or zone not in self.zones:
            raise ValueError("Choose a valid named timezone.")
        self.preferences.set(uid, "account.timezone", zone)

