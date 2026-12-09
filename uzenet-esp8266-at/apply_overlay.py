#!/usr/bin/env python3
"""Apply/update the UzeNet auto-link extension in NONOS SDK v3.0 examples/at."""
from pathlib import Path
import shutil
import sys

if len(sys.argv) != 2:
    raise SystemExit("usage: apply_overlay.py /path/to/ESP8266_NONOS_SDK")

sdk = Path(sys.argv[1]).resolve()
user = sdk / "examples" / "at" / "user"
main = user / "user_main.c"
if not main.exists():
    raise SystemExit(f"not an ESP8266 NONOS SDK v3.0 tree: {main} missing")
text = main.read_text()
changed = False

if '#include "user_interface.h"' not in text:
    raise SystemExit('unexpected user_main.c: include anchor missing')
if '#include "uzenet_autolink.h"' not in text:
    text = text.replace('#include "user_interface.h"',
                        '#include "user_interface.h"\n#include "uzenet_autolink.h"')
    changed = True

# Reserve 0xF8000 once in each AT partition table. This is immediately below
# the v3.0 WPA/SSL/AT-parameter sectors in supported 1024+1024 maps.
if '{ SYSTEM_PARTITION_AT_PARAMETER,' not in text:
    raise SystemExit('unexpected user_main.c: partition anchor missing')
if 'SYSTEM_PARTITION_CUSTOMER_BEGIN, 0x000F8000' not in text:
    lines = text.splitlines()
    out = []
    for line in lines:
        if '{ SYSTEM_PARTITION_AT_PARAMETER,' in line:
            indent = line[:len(line) - len(line.lstrip())]
            out.append(indent +
                       '{ SYSTEM_PARTITION_CUSTOMER_BEGIN, 0x000F8000, 0x1000},')
        out.append(line)
    text = '\n'.join(out) + '\n'
    changed = True

needle = 'at_funcationType at_custom_cmd[] = {'
idx = text.find(needle)
if idx < 0:
    raise SystemExit('unexpected user_main.c: command array missing')
if 'UZENET_AT_COMMAND_ENTRY' not in text:
    idx = text.find('\n', idx) + 1
    text = text[:idx] + '    UZENET_AT_COMMAND_ENTRY,\n' + text[idx:]
    changed = True

needle = 'at_cmd_array_regist(&at_custom_cmd[0], sizeof(at_custom_cmd)/sizeof(at_custom_cmd[0]));'
if needle not in text:
    raise SystemExit('unexpected user_main.c: registration anchor missing')
if 'UzenetAutoLinkInit();' not in text:
    text = text.replace(needle, needle + '\n    UzenetAutoLinkInit();')
    changed = True

if changed:
    main.write_text(text)

# Always refresh implementation files. This makes repeated builds deterministic
# when the overlay source itself is updated after the SDK was initially patched.
src = Path(__file__).resolve().parent / 'user'
for name in ('uzenet_autolink.c', 'uzenet_autolink.h'):
    shutil.copy2(src / name, user / name)

print(('Applied' if changed else 'Refreshed') + ' UzeNet auto-link extension in ' + str(user))
