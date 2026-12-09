# Signup email verification with Resend

Web signup now defaults to requiring proof of email ownership. Existing accounts
and UNTool invitation enrollment continue to work without adding an email.
Email is not published in player profiles. Email password recovery is not added;
keep the existing one-time account recovery code.

## Configure Resend (recommended)

1. Create an account at https://resend.com/signup (Google/GitHub sign-in is available).
2. Add `uzenet.us` under Domains. Copy the exact DNS records Resend provides into
   your DNS provider and wait for verification. Do not replace the website A
   record or existing root-domain mail MX records; use the precise hostnames shown.
3. Create a **Sending access** API key restricted to this domain.
4. Use a sender such as `signup@uzenet.us`. Disable click/open tracking for
   verification messages so bearer links are not rewritten or tracked.
   Receiving replies requires a separate mailbox; Resend does not create one.

The free transactional tier currently allows 3,000 emails/month and 100/day.
Check [current pricing](https://resend.com/pricing) and
[domain setup](https://resend.com/docs/dashboard/domains/introduction).
Provider acceptance does not guarantee inbox delivery.

SMTP2GO remains supported for existing installations: set
`UZENET_EMAIL_PROVIDER=smtp2go` and `UZENET_SMTP2GO_API_KEY` instead of the Resend
key. Its own account-signup restrictions are separate from UzeNet signup.

## Configure UzeNet

Deploy this source with the core installer as described in
[the AWS guide](AWS_TEST_SERVER.md). Its upgrade adds missing settings without
overwriting existing values. Back up the database before upgrading. The new
`signup_email_tokens` table is created automatically and existing users are kept.

On the VM, run `sudoedit /etc/uzenet/api.env` and set these entries once:

```ini
UZENET_REGISTRATION_MODE=open
UZENET_EMAIL_VERIFICATION_REQUIRED=1
UZENET_PUBLIC_URL=https://uzenet.us
UZENET_EMAIL_FROM=signup@uzenet.us
UZENET_EMAIL_PROVIDER=resend
UZENET_RESEND_API_KEY=YOUR_PRIVATE_API_KEY
UZENET_TURNSTILE_SITEKEY=YOUR_PUBLIC_SITE_KEY
UZENET_TURNSTILE_SECRET=YOUR_PRIVATE_TURNSTILE_SECRET
UZENET_TURNSTILE_HOSTNAME=uzenet.us
```

Configure a Cloudflare Turnstile widget for `uzenet.us`; the existing
`configure-uzenet-turnstile.sh` can also configure it. Paste secrets directly on
the server, not into chat, Git, ROMs, or browser JavaScript. Keep `api.env` owned
by root, readable only by root and the service group (root:uzenet, mode 0640).
Restart with `sudo systemctl restart uzenet-api`.

The current live server remains invitation-only until configured and updated.
Leaving required email-provider settings empty disables open signup rather than
silently skipping verification. `UZENET_EMAIL_VERIFICATION_REQUIRED=0` explicitly
restores legacy no-email web signup; it is intended for compatibility/testing,
not this public deployment. `invite` and `closed` modes disable email signup.

## User flow and protections

- Enter an email and complete Turnstile on `/register.html`.
- Receive a plain-text, 30-minute link; open it, choose player names/password,
  and complete Turnstile. No account or password is stored before this step.
- Successful registration atomically consumes all links for that email, stores
  the verified email, signs in, and displays the recovery code once.
- Signup links are 256-bit random bearer tokens. Only SHA-256 digests are stored.
  URL fragments keep tokens out of HTTP access logs; the page removes the
  fragment from the address bar. Email scanners fetching links do not consume them.
- Resend limit: three emails per address per hour; five requests per IP per hour.
  Existing-address and address-throttling responses are deliberately identical.
  Earlier links remain valid until expiry or successful signup. Failed sends
  remove their token. Expired pending records are pruned on subsequent requests.
- SMTP2GO HTTP 200 responses are checked for actual send success; acceptance
  does not guarantee inbox delivery. Errors do not return provider details or keys.
- The public URL is a fixed HTTPS configuration value, never an incoming Host header.

## Validation

`make -C uzenet-api test` includes email signup regression tests with a fake mail
sender (no emails). They cover bypass attempts, Turnstile, malformed addresses,
expiry, one-time/concurrent consumption, transaction rollback, rate limits,
delivery failure, SMTP2GO error responses, and invitation-only/unconfigured modes.
`make -C uzenet-site test` validates the signup markup and JavaScript syntax.

After configuring a real key, personally request a link to an inbox you control.
Confirm the sender/domain authentication, click it, finish signup, save the
recovery code, then test UNTool browser pairing. Check Resend activity for
delivery failures. Live delivery requires your email-provider account and is not
claimed by the automated fake-sender tests.

Validation performed on 2026-10-20: the full API `make test` suite passed in an
isolated source directory on the Ubuntu VM. Site markup contracts, all site
JavaScript syntax checks, and core installer shell syntax passed. The live API,
its configuration, and real email delivery were not changed/tested by this run.

Resend provider tests also cover authenticated request formatting, verified signup,
missing credentials, and provider failures. Tests never send real email.

## Turnstile hostname troubleshooting

Cloudflare error `110200` means the page hostname is not authorized for the configured widget.
In Cloudflare → Turnstile → the widget's Settings → Hostname Management, add `uzenet.us`
(without a scheme or path) and save. Ensure the widget's site key matches `/api/config`.
Reload registration after saving. The page displays the error and disables submission until
verification succeeds; server-side token, hostname and action checks remain enforced.
See [Cloudflare hostname management](https://developers.cloudflare.com/turnstile/additional-configuration/hostname-management/).
