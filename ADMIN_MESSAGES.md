# Admin messages

Open `/admin/messages.html`, or Messages in the administration navigation.
The badge refreshes every minute while visible. Read state is per administrator;
dismissal applies to all administrators and records actor/time in the audit log.
Pending messages appear first, with at most 100 messages returned per request.
An unread count includes all pending messages, including those outside that page.

The API requires `admin.access`. GET `/api/admin/messages` returns the inbox;
POST `/api/admin/messages/ID` accepts `{"action":"read"}` or
`{"action":"dismiss"}` and requires the session CSRF token. No public message
submission endpoint exists. Only internal server producers can create notices.

Directory checks post a deduplicated notice when a peer cannot be verified.
Dismissed notices stay suppressed until recovery or removal withdraws the event.
A later failure creates a new notice. Opening a page does not mark messages read.

Future signed federation introductions can use `trust_request` messages with
expiry and explicit provenance/scope fields once that protocol is defined.
Currently trust approval and blocking are unavailable, and all attempted approval
API actions are rejected. Inbox state never alters federation trust. Withdrawal
and expiry close requests without approving them. Email notification is not enabled.

Validation: `python3 uzenet-api/tests/test_admin_messages.py` and
`node uzenet-site/test_inbox_ui.js` (Playwright and Edge).
