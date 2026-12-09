#!/usr/bin/env python3
from pathlib import Path

ROOT = Path(__file__).resolve().parent
html = (ROOT / "admin" / "index.html").read_text(encoding="utf-8")
js = (ROOT / "admin" / "admin.js").read_text(encoding="utf-8")

for marker in (
    'id="roomState"', 'id="roomMetrics"', 'id="roomClients"', 'id="roomMatches"',
    'id="roomTunnels"', 'id="radioState"', 'id="radioMetrics"', 'id="radioSessions"', 'id="refreshOps"',
):
    assert marker in html, marker

assert 'api("/api/admin/operations")' in js
assert 'setInterval' in js and '5000' in js
assert 'document.hidden' in js
assert 'certificate' in js and 'buffer_capacity' in js and 'running_matches' in js
assert 'rom_build' in js and 'catalog_result' in js and 'Updater' in js and 'client.ip' in js
assert '/api/admin/radio/restart' in js and 'X-CSRF-Token' in js and 'Restart' in js
print("PASS: admin Room/Radio operations dashboard wiring")

for marker in ('id="inviteCreateForm"','id="inviteName"','id="inviteDays"','id="inviteSecretBox"','id="inviteList"','id="showTerminalInvites"'):
    assert marker in html, marker
assert 'api("/api/admin/invites")' in js
assert 'inviteSecretCode' in js and 'navigator.clipboard.writeText' in js
assert '/api/admin/invites/${invite.id}' in js and 'method:"DELETE"' in js
assert 'replace_device_id:device.id' in js and 'Replace / renew / recover' in js
assert 'existing certificate stays valid until the new one proves possession' in js
print("PASS: admin forum-invite issue/list/revoke/transactional-replacement UI wiring")

assert 'renewal_state === "renew_now"' in js and 'Renew / recover' in js
print("PASS: admin certificate renewal/recovery state wiring")
for marker in ('id="enrollmentLifecycle"','id="lifecycleState"','id="lifecycleMetrics"','id="lifecycleWarnings"','id="lifecycleDetail"'):
    assert marker in html, marker
assert 'api("/api/admin/lifecycle")' in js
assert 'ca_key_present' in js and 'server_days_remaining' in js and 'client_certificates' in js
assert 'PRIVATE KEY MISSING' in js and '60000' in js
print("PASS: admin enrollment-PKI lifecycle warning dashboard wiring")

