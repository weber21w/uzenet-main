#!/usr/bin/env python3
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
install = (ROOT / "install-uzenet-core.sh").read_text(encoding="utf-8")
wrapper = (ROOT / "uzenet-api" / "uzenet-enrollment").read_text(encoding="utf-8")
manage = (ROOT / "uzenet-api" / "enrollment_manage.py").read_text(encoding="utf-8")
ca = (ROOT / "uzenet-api" / "enrollment_ca.py").read_text(encoding="utf-8")
maint = (ROOT / "uzenet-maintenance.py").read_text(encoding="utf-8")

for marker in (
    'install -m 0755 "$SCRIPT_DIR/uzenet-api/uzenet-enrollment"',
    'install -m 0755 "$SCRIPT_DIR/uzenet-api/runtime_ca.py"',
    '/etc/uzenet/runtime/runtime-ca.crt',
    '/etc/uzenet/runtime/room-server.crt',
    'uzenet-runtime-cert-renew.timer',
    'renew-server --if-within-days 60 --restart-service uzenet-room.service',
    'uzenet-enroll-bridge.service',
    'Environment=UZENET_ENROLL_PORT=34569',
    'UZENET_ENROLL_TLS_CERT=/etc/uzenet/enrollment-next/enroll-server.crt',
    'uzenet-enrollment-cert-renew.timer',
    'renew-server --if-within-days 60',
    'UZENET_CERT_RENEW_BEFORE_DAYS=180',
    'enrollment_ca.py" refresh-client-ca',
):
    assert marker in install, marker

assert '/opt/uzenet/uzenet-api/enrollment_manage.py' in wrapper
for marker in ('prepare-ca-rotation', 'commit-ca-rotation', 'rollback-ca-rotation', 'retire-previous'):
    assert marker in manage, marker
for marker in ('DEFAULT_CA_DAYS = 10958', 'DEFAULT_SERVER_DAYS = 825', 'commit_rotation', 'rollback_rotation'):
    assert marker in ca, marker
for marker in ('etc/uzenet/enrollment-next', 'etc/uzenet/enrollment-previous', 'etc/uzenet/runtime', 'uzenet-enroll-bridge.service', 'uzenet-enrollment-cert-renew.timer', 'uzenet-runtime-cert-renew.timer'):
    assert marker in maint, marker

print("PASS: installer/maintenance wire enrollment leaf renewal and root-CA overlap lifecycle")
