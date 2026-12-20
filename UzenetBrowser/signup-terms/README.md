# Signup agreement

New account registration requires explicit acceptance covering UzeNet's
open source, recreational purpose, prohibited unlawful/malicious/abusive use,
and activity/connection metadata logging for security and abuse investigations.
The logging notice describes bounded retention and does not claim full packet
or content capture. It adds no arbitration, liability waiver or other provisions.

Version 2026-12-14-v1 has a public JSON representation at
`/api/service-agreement`, a current standalone `/service-agreement.html` page,
and an immutable `/service-agreement-2026-12-14-v1.html` copy. The form renders
the API's paragraphs using textContent. The API rejects missing, false,
non-boolean and stale-version acceptance before CAPTCHA/email token consumption.

Acceptance is stored atomically with registration in account_agreements:
user ID, version, exact text digest, server time, signup IP and source. Existing
accounts are not backfilled as having accepted. Website signup uses an unchecked
required checkbox. UNTool build 2026121501 shows the full notice before requesting
a certificate: A agrees and continues; B cancels. Accepted requests carry
`AGREE:2026-12-14-v1` over enrollment TLS. Invitation and persistent guest accounts
cannot be created until the server has a current receipt; it checks again and
transfers the receipt inside the account transaction. No website visit is needed
with this UNTool build. Existing-account device/repair invitations preserve their
enrollment behavior.

The companion `/console-agreement.html` page lets recipients approve older
UNTool invitations or guest TV codes, then retry on the console. Acceptance is
bound to one invitation and expires with it. Direct console email signup also
supports the on-console prompt when that separate feature is installed/enabled;
this deployment does not enable it. Trusted internal fixture/admin register()
calls are not public signup routes. Existing accounts receive no fabricated
acceptance records.

prepare.py transforms reviewed production baselines. apply_local.py applies the
same anchors to sibling API/site source while preserving unrelated local edits.
deploy.py checks every installed/staged hash, runs disposable account tests,
keeps rollback files, installs the API first and restarts only uzenet-api, then
publishes the page. Rollback never rewinds the account database. The additive
agreement table and genuine registrations are preserved.

Checks: test_agreement.py (six WSGI/SQLite tests), test_ui.cjs (actual signup in a
local fixture), and test_public.cjs (read-only live verification, no email/signup).
The local account/ROM schema-upgrade regression also passes. Baseline/local
backups and operational payloads are not public website assets.

`all-new/` contains the invitation/guest approval gate and its deployment receipt.
`console/` contains the direct UNTool prompt, exact published-source build,
single padded ROM, source release, and enrollment protocol update. Only
`UN_TOOL.UZE` is needed on the SD card. Console validation includes 19 disposable
account tests, real loopback TLS invitation/guest enrollment, native cancel/agree
and exact policy-screen checks, the existing host suite, and AVR size/timing
guards. Physical hardware testing is not implied.
