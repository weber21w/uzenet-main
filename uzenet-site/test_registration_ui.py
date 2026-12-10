#!/usr/bin/env python3
from html.parser import HTMLParser
from pathlib import Path


HERE = Path(__file__).resolve().parent


class Inspector(HTMLParser):
    def __init__(self):
        super().__init__()
        self.ids = set()
        self.scripts = set()

    def handle_starttag(self, tag, attrs):
        values = dict(attrs)
        if "id" in values:
            self.ids.add(values["id"])
        if tag == "script" and values.get("src"):
            self.scripts.add(values["src"])


def inspect(filename: str) -> Inspector:
    parser = Inspector()
    parser.feed((HERE / filename).read_text(encoding="utf-8"))
    return parser


register = inspect("register.html")
assert {
    "registerForm",
    "emailForm",
    "signupEmail",
    "emailButton",
    "displayName",
    "displayName10",
    "displayName7",
    "displayName4",
    "password",
    "confirmPassword",
    "turnstileContainer",
    "registerMsg",
    "recoveryCode",
    "registrationTitle",
    "registrationIntro",
    "registrationPrompt",
    "continueToAccount",
} <= register.ids
assert any(item.startswith("/register.js?v=") for item in register.scripts)
assert any(item.startswith("/password-visibility.js?v=") for item in register.scripts)
assert any("challenges.cloudflare.com/turnstile/" in item for item in register.scripts)
register_js = (HERE / "register.js").read_text(encoding="utf-8")
assert 'typeof window.turnstile.render === "function"' in register_js
assert 'window.turnstile.render(container' in register_js
assert 'config.registration_mode === "invite"' in register_js
assert 'enter the PM code in UNTool' in register_js
assert '"Account created"' in register_js
assert 'registrationPrompt").classList.add("hidden")' in register_js
assert 'display_name_10' in register_js and 'display_name_7' in register_js and 'display_name_4' in register_js

account = inspect("account.html")
assert {
    "accountView",
    "deviceList",
    "logoutButton",
    "rotateRecoveryButton",
    "accountRecoveryCode",
    "revokeAllDevicesButton",
    "gameNamesForm",
    "accountName10",
    "accountName7",
    "accountName4",
    "gameNamesMsg",
} <= account.ids
assert {"deviceForm", "newCode", "downloadCertificateButton", "certificateDownloadHint"}.isdisjoint(account.ids)
assert any(item.startswith("/account.js?v=") for item in account.scripts)
account_js = (HERE / "account.js").read_text(encoding="utf-8")
assert "devices = devices.filter(item => item.id !== device.id)" in account_js
assert 'api("/api/device-codes", {cache:"no-store"})' in account_js
assert 'method:"DELETE"' in account_js
assert 'api("/api/device-codes", {method:"DELETE"' in account_js
assert "Revoke every device and development certificate for this account?" in account_js
assert '"Certificate enrolled"' in account_js
assert 'device.not_after_at' in account_js and 'Expires:' in account_js
assert 'renewal_state === "renew_now"' in account_js and 'Renewal recommended' in account_js
assert 'CERTIFICATE EXPIRED' in account_js and 'recovery invite' in account_js
assert "UZCERT.BIN" not in account_js
assert 'api("/api/account/names"' in account_js
assert 'method:"POST"' not in account_js.split('byId("lichessForm")')[0]

recovery = inspect("recover.html")
assert {
    "recoveryForm",
    "recoveryName",
    "recoveryCode",
    "password",
    "confirmPassword",
    "turnstileContainer",
    "recoveryMsg",
    "newRecoveryCode",
} <= recovery.ids
assert any(item.startswith("/recover.js?v=") for item in recovery.scripts)
assert any(item.startswith("/password-visibility.js?v=") for item in recovery.scripts)
assert any("challenges.cloudflare.com/turnstile/" in item for item in recovery.scripts)
recover_js = (HERE / "recover.js").read_text(encoding="utf-8")
assert 'typeof window.turnstile.render === "function"' in recover_js
assert 'window.turnstile.render(container' in recover_js

home = inspect("index.html")
assert {"loginName", "loginPassword"} <= home.ids
assert any(item.startswith("/password-visibility.js?v=") for item in home.scripts)
assert "6-digit code" not in (HERE / "index.html").read_text(encoding="utf-8")

password_js = (HERE / "password-visibility.js").read_text(encoding="utf-8")
assert 'input.type = showing ? "text" : "password"' in password_js
assert "aria-pressed" in password_js

all_public_text = "\n".join(
    (HERE / name).read_text(encoding="utf-8")
    for name in ("index.html", "register.html", "recover.html", "account.html")
)
assert 'type="email"' in (HERE / "register.html").read_text(encoding="utf-8")
assert "email_token" in register_js and "/api/signup-email" in register_js

print("PASS: invitation onboarding, recovery, login, and certificate-device management UI")

assert 'device.invite_state === "enrolling"' in account_js
assert 'Replacement credential pending' in account_js
assert 'Enrollment pending' in account_js
assert 'Replacement in progress' in account_js
assert 'pending replacement' in account_js
assert 'window.confirm(warning)' in account_js
