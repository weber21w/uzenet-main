"""External SDK/reference locations, independent of the project's parent folder."""
import os
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SDK = Path(os.environ.get('UZEBOX_SDK', 'C:/uzebox-master'))
SFA2 = Path(os.environ.get('SFA2_SOURCE', str(SDK / 'demos/SFA2')))
FIRMWARE = Path(os.environ.get('UZENET_FIRMWARE', str(ROOT.parents[1] / 'custom-firmware')))
EMULATOR = Path(os.environ.get('MK_EMULATOR', str(ROOT / ('default/cuzebox-sfa2.exe' if os.name=='nt' else 'tools/vendor/cuzebox-linux'))))
