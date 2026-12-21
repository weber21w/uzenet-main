#!/usr/bin/env bash
# Run inside the private server staging directory. No service or catalog writes.
set -euo pipefail
FW=source/custom-firmware
COMMON=("$FW"/src/un_{wire,endpoint,services,game,client,direct,relay,pace,oob}.c)
gcc -std=c99 -O2 -Wall -Wextra -Werror -I"$FW/include" "${COMMON[@]}" \
    "$FW/tests/relay_crypto.c" "$FW/tests/test_endpoint.c" -lcrypto -o test_endpoint
./test_endpoint | tee endpoint-check.txt
gcc -std=c99 -O2 -Wall -Wextra -Werror -fPIC -shared -I"$FW/include" \
    source/uzenet-browser/endpoint.c "${COMMON[@]}" -lcrypto -o endpoint.so
python3 - <<'PY'
import ctypes,hashlib,json,pathlib,subprocess
new=pathlib.Path('endpoint.so').resolve();old=pathlib.Path('/opt/uzenet/uzenet-browser/endpoint.so')
def symbols(p):
    return {line.split()[-1] for line in subprocess.check_output(['nm','-D','--defined-only',str(p)],text=True).splitlines() if line.split()[-1].startswith('browser_')}
assert symbols(new)==symbols(old),(symbols(new),symbols(old))
lib=ctypes.CDLL(str(new));lib.browser_new.restype=ctypes.c_void_p
lib.browser_free.argtypes=[ctypes.c_void_p]
instance=lib.browser_new();assert instance;lib.browser_free(instance)
result=dict(passed=True,old_sha256=hashlib.sha256(old.read_bytes()).hexdigest(),
            new_sha256=hashlib.sha256(new.read_bytes()).hexdigest(),exports=sorted(symbols(new)))
pathlib.Path('backend-checks.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result))
PY
