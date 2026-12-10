#!/usr/bin/env bash
set -euo pipefail

PROJECT_ROOT="$(cd -- "$(dirname -- "$0")/.." && pwd)"
CONFIGURATOR="$PROJECT_ROOT/configure-uzenet-turnstile.sh"
TEMP_DIR="$(mktemp -d)"
trap 'rm -rf "$TEMP_DIR"' EXIT

ENV_FILE="$TEMP_DIR/api.env"
SECRET_FILE="$TEMP_DIR/turnstile.secret"

cat >"$ENV_FILE" <<'EOF'
UZENET_DB_PATH=/var/lib/uzenet/accounts.db
UZENET_DEVICE_PEPPER=keep-this-pepper
UZENET_SESSION_SECRET=keep-this-session-secret
UZENET_TURNSTILE_SITEKEY=
UZENET_TURNSTILE_SECRET=
UZENET_TURNSTILE_HOSTNAME=old.example
UZENET_COOKIE_SECURE=1
EOF
printf '%s\n' '0x4AAAA-test-private-secret' >"$SECRET_FILE"

bash "$CONFIGURATOR" \
	--env-file "$ENV_FILE" \
	--hostname UZENET.DDNS.NET \
	--sitekey 0x4AAAA-test-public-sitekey \
	--secret-file "$SECRET_FILE" \
	--no-restart >/dev/null

grep -qx 'UZENET_DEVICE_PEPPER=keep-this-pepper' "$ENV_FILE"
grep -qx 'UZENET_SESSION_SECRET=keep-this-session-secret' "$ENV_FILE"
grep -qx 'UZENET_TURNSTILE_SITEKEY=0x4AAAA-test-public-sitekey' "$ENV_FILE"
grep -qx 'UZENET_TURNSTILE_SECRET=0x4AAAA-test-private-secret' "$ENV_FILE" # gitleaks:allow -- expected synthetic test fixture, not a service credential
grep -qx 'UZENET_TURNSTILE_HOSTNAME=uzenet.ddns.net' "$ENV_FILE"
[[ "$(stat -c '%a' "$ENV_FILE")" == "640" ]]

if bash "$CONFIGURATOR" \
	--env-file "$ENV_FILE" \
	--hostname uzenet.ddns.net \
	--sitekey only-one-key \
	--no-restart >/dev/null 2>&1; then
	echo "FAIL: accepted --sitekey without --secret-file" >&2
	exit 1
fi

if grep -q 'private-secret' <(
	bash "$CONFIGURATOR" \
		--env-file "$ENV_FILE" \
		--hostname uzenet.ddns.net \
		--sitekey 0x4AAAA-test-public-sitekey \
		--secret-file "$SECRET_FILE" \
		--no-restart
); then
	echo "FAIL: secret appeared in command output" >&2
	exit 1
fi

for service in \
	uzenet-identity.service \
	uzenet-room.service \
	uzenet-radio.service \
	uzenet-api.service; do
	grep -Fq "systemctl restart $service" "$PROJECT_ROOT/install-uzenet-core.sh" \
		|| {
			echo "FAIL: installer rerun does not restart $service" >&2
			exit 1
		}
done

grep -Fq 'Local API verified (invite-only enrollment).' "$PROJECT_ROOT/install-uzenet-core.sh" \
	|| {
		echo "FAIL: installer lacks post-restart API verification" >&2
		exit 1
	}
grep -Fq 'the router may lack NAT loopback' "$PROJECT_ROOT/install-uzenet-core.sh" \
	|| {
		echo "FAIL: installer lacks NAT-loopback guidance" >&2
		exit 1
	}
grep -Fq 'Reuse the existing Turnstile keys? [Y/n]' \
	"$PROJECT_ROOT/install-uzenet-core.sh" \
	|| {
		echo "FAIL: installer does not offer to reuse existing Turnstile keys" >&2
		exit 1
	}
grep -Fq 'The key values will not be displayed.' \
	"$PROJECT_ROOT/install-uzenet-core.sh" \
	|| {
		echo "FAIL: installer does not protect existing key values" >&2
		exit 1
	}

echo "PASS: secure Turnstile installer configuration"
