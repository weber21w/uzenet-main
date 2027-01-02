#!/usr/bin/env bash
set -euo pipefail

if [[ "$(id -u)" != "0" ]]; then
	exec sudo bash "$0" "$@"
fi

SCRIPT_DIR="$(cd -- "$(dirname -- "$0")" && pwd)"
DOMAIN=""
RELAY_IPV4="auto"
CERT_EMAIL=""
SKIP_CERT=0
WWW_REDIRECT=1
INSTALL_DEPS=1
TURNSTILE_SITEKEY=""
TURNSTILE_SECRET_FILE=""
TURNSTILE_PROMPT=1

usage(){
	cat <<'EOF'
Usage:
  sudo ./install-uzenet-core.sh --domain HOSTNAME --cert-email ADDRESS [options]

Installs Identity, Room, Radio, invite enrollment, the account API, and website.

Options:
  --domain HOSTNAME   Public hostname, for example uzenet.ddns.net
  --cert-email ADDRESS
                      Let's Encrypt certificate-notice address
  --email ADDRESS     Compatibility alias for --cert-email
  --relay-ipv4 ADDRESS
                      Override public UDP IPv4; default: preserve existing or detect
  --skip-cert         Keep existing /etc/uzenet/server.crt and server.key
  --www               Serve www.HOSTNAME and redirect to HOSTNAME (default)
  --no-www            Use only HOSTNAME, for example for dynamic-DNS subdomains
  --no-deps           Do not install Ubuntu build/runtime packages
  --turnstile-sitekey KEY
                      Public Turnstile site key for unattended installation
  --turnstile-secret-file PATH
                      Read the private Turnstile secret from PATH
  --no-turnstile-prompt
                      Leave web recovery without Turnstile instead of prompting
  -h, --help          Show this help

Before certificate issuance, HOSTNAME and www.HOSTNAME must resolve to this
server and public TCP port 80 must reach it. Use --no-www if only HOSTNAME exists.

New accounts are invitation-only. Interactive installations may configure
Cloudflare Turnstile for web recovery; the secret is entered with terminal echo disabled. For unattended use, supply both
--turnstile-sitekey and --turnstile-secret-file.
EOF
}

die(){
	echo "ERROR: $*" >&2
	exit 1
}

while [[ $# -gt 0 ]]; do
	case "$1" in
		--domain)
			[[ $# -ge 2 ]] || die "--domain needs a value"
			DOMAIN="$2"
			shift 2
			;;
		--cert-email|--email)
			[[ $# -ge 2 ]] || die "$1 needs a value"
			CERT_EMAIL="$2"
			shift 2
			;;
		--relay-ipv4)
			[[ $# -ge 2 ]] || die "--relay-ipv4 needs a value"
			RELAY_IPV4="$2"
			shift 2
			;;
		--skip-cert)
			SKIP_CERT=1
			shift
			;;
		--www)
			WWW_REDIRECT=1
			shift
			;;
		--no-www)
			WWW_REDIRECT=0
			shift
			;;
		--no-deps)
			INSTALL_DEPS=0
			shift
			;;
		--turnstile-sitekey)
			[[ $# -ge 2 ]] || die "--turnstile-sitekey needs a value"
			TURNSTILE_SITEKEY="$2"
			shift 2
			;;
		--turnstile-secret-file)
			[[ $# -ge 2 ]] || die "--turnstile-secret-file needs a value"
			TURNSTILE_SECRET_FILE="$2"
			shift 2
			;;
		--no-turnstile-prompt)
			TURNSTILE_PROMPT=0
			shift
			;;
		-h|--help)
			usage
			exit 0
			;;
		*)
			die "unknown option: $1"
			;;
	esac
done

[[ -n "$DOMAIN" ]] || die "--domain is required"
[[ ${#DOMAIN} -le 253 ]] || die "--domain is too long"
[[ "$DOMAIN" =~ ^[A-Za-z0-9]([A-Za-z0-9.-]*[A-Za-z0-9])?$ ]] \
	|| die "--domain is not a valid hostname"
[[ "$DOMAIN" == *.* && "$DOMAIN" != *..* ]] \
	|| die "--domain must be a fully-qualified hostname"
DOMAIN="${DOMAIN,,}"
HTTP_HOSTS="http://$DOMAIN"
CERT_DOMAINS=(-d "$DOMAIN")
if [[ "$WWW_REDIRECT" == 1 ]]; then
	HTTP_HOSTS+=", http://www.$DOMAIN"
	CERT_DOMAINS+=(-d "www.$DOMAIN")
fi
if [[ "$SKIP_CERT" == "0" ]]; then
	[[ -n "$CERT_EMAIL" ]] \
		|| die "--cert-email is required unless --skip-cert is used"
fi
if [[ -n "$TURNSTILE_SITEKEY" || -n "$TURNSTILE_SECRET_FILE" ]]; then
	[[ -n "$TURNSTILE_SITEKEY" && -n "$TURNSTILE_SECRET_FILE" ]] \
		|| die "--turnstile-sitekey and --turnstile-secret-file must be supplied together"
	[[ "$TURNSTILE_PROMPT" == "1" ]] \
		|| die "Turnstile key options conflict with --no-turnstile-prompt"
fi

if [[ "$INSTALL_DEPS" == "1" ]]; then
	apt-get update
	DEBIAN_FRONTEND=noninteractive apt-get install -y \
		build-essential pkg-config python3 python3-qrcode ca-certificates certbot caddy \
		gunicorn rsync sqlite3 libsqlite3-dev nodejs openssl \
		libssl-dev libcurl4-openssl-dev \
		libavformat-dev libavcodec-dev libavutil-dev libswresample-dev libicu-dev \
		ffmpeg
fi

for tool in gcc make pkg-config python3 node systemctl install rsync caddy; do
	command -v "$tool" >/dev/null 2>&1 || die "missing required tool: $tool"
done
GUNICORN_BIN="$(command -v gunicorn || command -v gunicorn3 || true)"
[[ -n "$GUNICORN_BIN" ]] || die "missing required tool: gunicorn or gunicorn3"

# Resolve before changing services; never fall back to an unreachable private IP.
python3 "$SCRIPT_DIR/configure-room-network.py" --domain "$DOMAIN" --ipv4 "$RELAY_IPV4"

if ! getent group uzenet >/dev/null 2>&1; then
	groupadd --system uzenet
fi
if ! id -u uzenet >/dev/null 2>&1; then
	useradd --system --gid uzenet --home-dir /var/lib/uzenet \
		--create-home --shell /usr/sbin/nologin uzenet
fi
if id -u caddy >/dev/null 2>&1; then
	usermod -a -G uzenet caddy
fi

install -d -o uzenet -g uzenet -m 0755 /run/uzenet
getent group uzenet-preferences >/dev/null || groupadd --system uzenet-preferences
usermod -a -G uzenet-preferences uzenet
install -d -o root -g uzenet-preferences -m 2770 /var/lib/uzenet/preferences
install -d -o uzenet -g uzenet -m 0750 \
	/var/lib/uzenet /var/lib/uzenet/roms /var/lib/uzenet/firmware /var/lib/uzenet/firmware/esp8266 /var/lib/uzenet-radio /var/lib/uzenet-radio/favorites
install -d -o uzenet -g uzenet -m 0700 /var/lib/uzenet/enrollments
install -d -o uzenet -g uzenet -m 0700 /var/lib/uzenet/boot
install -d -o root -g uzenet -m 0750 /etc/uzenet
install -d -o root -g uzenet -m 0750 /etc/uzenet/enrollment /etc/uzenet/runtime
install -d -o root -g root -m 0700 /var/backups/uzenet
install -d -o root -g root -m 0755 \
	/opt/uzenet/uzenet-api /opt/uzenet/uzenet-score /opt/uzenet/uzenet-site /var/www/letsencrypt

cat >/etc/tmpfiles.d/uzenet.conf <<'EOF'
d /run/uzenet 0755 uzenet uzenet -
EOF
systemd-tmpfiles --create /etc/tmpfiles.d/uzenet.conf

if [[ ! -f /etc/uzenet/api.env ]]; then
	DEVICE_PEPPER="$(openssl rand -hex 32)"
	SESSION_SECRET="$(openssl rand -hex 32)"
	cat >/etc/uzenet/api.env <<EOF
UZENET_DB_PATH=/var/lib/uzenet/accounts.db
UZENET_DEVICE_PEPPER=$DEVICE_PEPPER
UZENET_SESSION_SECRET=$SESSION_SECRET
UZENET_TURNSTILE_SITEKEY=
UZENET_TURNSTILE_SECRET=
UZENET_TURNSTILE_HOSTNAME=$DOMAIN
UZENET_REGISTRATION_MODE=invite
UZENET_COOKIE_SECURE=1
UZENET_SCRYPT_N=131072
UZENET_GEOIP_ENDPOINT=https://ipwho.is/{ip}
UZENET_ROM_DIR=/var/lib/uzenet/roms
UZENET_ROM_MAX_BYTES=268435456
UZENET_CERT_RENEW_BEFORE_DAYS=180
UZENET_ROOM_STATUS_PATH=/run/uzenet/room-status.json
UZENET_RADIO_STATUS_PATH=/run/uzenet/radio-status.json
UZENET_ROMS_STATUS_PATH=/run/uzenet/roms-status.json
UZENET_RADIO_CONTROL_PATH=/run/uzenet/radio-control.sock
UZENET_RADIO_HEALTH_PATH=/var/lib/uzenet-radio/station-health.tsv
EOF
fi
# Browser pairing uses only a public URL; keep any administrator override.
if ! grep -q '^UZENET_PAIR_URL=' /etc/uzenet/api.env; then
    PAIR_URL="https://$DOMAIN/pair.html"
    if (( ${#PAIR_URL} <= 64 )); then
        echo "UZENET_PAIR_URL=$PAIR_URL" >>/etc/uzenet/api.env
    else
        echo 'UZENET_PAIR_URL=' >>/etc/uzenet/api.env
        echo 'Browser pairing needs an HTTPS page URL of at most 64 characters; set UZENET_PAIR_URL in api.env.'
    fi
fi
if ! grep -q '^UZENET_REGISTRATION_MODE=' /etc/uzenet/api.env; then
	echo 'UZENET_REGISTRATION_MODE=invite' >>/etc/uzenet/api.env
fi
# Email verification fails closed until the email provider and Turnstile are configured.
# Preserve credentials and explicit administrator choices on upgrades.
# Keep a previously configured SMTP2GO installation working; otherwise prefer Resend.
EMAIL_PROVIDER_DEFAULT=resend
if grep -q '^UZENET_SMTP2GO_API_KEY=.' /etc/uzenet/api.env; then
    EMAIL_PROVIDER_DEFAULT=smtp2go
fi
for EMAIL_SETTING in "UZENET_EMAIL_PROVIDER=$EMAIL_PROVIDER_DEFAULT" "UZENET_RESEND_API_KEY=" \
    "UZENET_EMAIL_VERIFICATION_REQUIRED=1" "UZENET_CONSOLE_SIGNUP=0" \
    "UZENET_PUBLIC_URL=https://$DOMAIN" "UZENET_EMAIL_FROM=" "UZENET_SMTP2GO_API_KEY="; do
    if ! grep -q "^${EMAIL_SETTING%%=*}=" /etc/uzenet/api.env; then
        printf '%s\n' "$EMAIL_SETTING" >>/etc/uzenet/api.env
    fi
done
if ! grep -q '^UZENET_GEOIP_ENDPOINT=' /etc/uzenet/api.env; then
	echo 'UZENET_GEOIP_ENDPOINT=https://ipwho.is/{ip}' >>/etc/uzenet/api.env
fi
if ! grep -q '^UZENET_ROM_DIR=' /etc/uzenet/api.env; then
	echo 'UZENET_ROM_DIR=/var/lib/uzenet/roms' >>/etc/uzenet/api.env
fi
if ! grep -q '^UZENET_ROM_MAX_BYTES=' /etc/uzenet/api.env; then
	echo 'UZENET_ROM_MAX_BYTES=268435456' >>/etc/uzenet/api.env
fi
ROM_MAX_CURRENT="$(sed -n 's/^UZENET_ROM_MAX_BYTES=//p' /etc/uzenet/api.env | tail -n1)"
if [[ "$ROM_MAX_CURRENT" =~ ^[0-9]+$ ]] && (( ROM_MAX_CURRENT < 8514048 || ROM_MAX_CURRENT == 67108864 )); then
	sed -i 's/^UZENET_ROM_MAX_BYTES=.*/UZENET_ROM_MAX_BYTES=268435456/' /etc/uzenet/api.env
fi
if ! grep -q '^UZENET_CERT_RENEW_BEFORE_DAYS=' /etc/uzenet/api.env; then
	echo 'UZENET_CERT_RENEW_BEFORE_DAYS=180' >>/etc/uzenet/api.env
fi
if ! grep -q '^UZENET_ROOM_STATUS_PATH=' /etc/uzenet/api.env; then
	echo 'UZENET_ROOM_STATUS_PATH=/run/uzenet/room-status.json' >>/etc/uzenet/api.env
fi
if ! grep -q '^UZENET_RADIO_STATUS_PATH=' /etc/uzenet/api.env; then
	echo 'UZENET_RADIO_STATUS_PATH=/run/uzenet/radio-status.json' >>/etc/uzenet/api.env
fi
if ! grep -q '^UZENET_ROMS_STATUS_PATH=' /etc/uzenet/api.env; then
	echo 'UZENET_ROMS_STATUS_PATH=/run/uzenet/roms-status.json' >>/etc/uzenet/api.env
fi
if ! grep -q '^UZENET_RADIO_CONTROL_PATH=' /etc/uzenet/api.env; then
	echo 'UZENET_RADIO_CONTROL_PATH=/run/uzenet/radio-control.sock' >>/etc/uzenet/api.env
fi
if ! grep -q '^UZENET_RADIO_HEALTH_PATH=' /etc/uzenet/api.env; then
	echo 'UZENET_RADIO_HEALTH_PATH=/var/lib/uzenet-radio/station-health.tsv' >>/etc/uzenet/api.env
fi
chown root:uzenet /etc/uzenet/api.env
chmod 0640 /etc/uzenet/api.env

# Canonical ESP8266 recovery firmware cache. The approved version is pinned by
# source; missing firmware is fetched from Espressif and converted to the fixed
# 4 MiB UZFW2 dependency used by UN_TOOL.UZE. A transient upstream failure must
# not make the rest of UzeNet un-installable; `uzenet-firmware sync` can retry.
install -m 0755 uzenet-firmware/uzenet-firmware.py /usr/local/sbin/uzenet-firmware
install -m 0644 uzenet-firmware/approved.json /etc/uzenet/firmware-approved.json
if ! /usr/local/sbin/uzenet-firmware status >/dev/null 2>&1; then
	if ! /usr/local/sbin/uzenet-firmware sync; then
		echo "WARNING: approved ESP-AT firmware cache is missing; run 'sudo uzenet-firmware sync' when Internet access is available." >&2
	fi
fi

turnstile_is_configured(){
	grep -Eq '^UZENET_TURNSTILE_SITEKEY=.+$' /etc/uzenet/api.env \
		&& grep -Eq '^UZENET_TURNSTILE_SECRET=.+$' /etc/uzenet/api.env
}

api_env_value(){
	local key="$1"
	local line
	while IFS= read -r line || [[ -n "$line" ]]; do
		if [[ "$line" == "$key="* ]]; then
			printf '%s' "${line#*=}"
			return 0
		fi
	done </etc/uzenet/api.env
	return 1
}

if [[ -n "$TURNSTILE_SITEKEY" ]]; then
	bash "$SCRIPT_DIR/configure-uzenet-turnstile.sh" \
		--env-file /etc/uzenet/api.env \
		--hostname "$DOMAIN" \
		--sitekey "$TURNSTILE_SITEKEY" \
		--secret-file "$TURNSTILE_SECRET_FILE" \
		--no-restart
elif turnstile_is_configured; then
	EXISTING_TURNSTILE_HOSTNAME="$(
		api_env_value UZENET_TURNSTILE_HOSTNAME || true
	)"
	EXISTING_TURNSTILE_HOSTNAME="${EXISTING_TURNSTILE_HOSTNAME,,}"
	if [[ "$EXISTING_TURNSTILE_HOSTNAME" != "$DOMAIN" ]]; then
		die "existing Turnstile keys are for '$EXISTING_TURNSTILE_HOSTNAME', not '$DOMAIN'; re-run with --turnstile-sitekey and --turnstile-secret-file"
	fi

	REUSE_TURNSTILE=1
	if [[ "$TURNSTILE_PROMPT" == "1" && -r /dev/tty && -w /dev/tty ]]; then
		echo
		echo "Existing Turnstile site and secret keys were found for $DOMAIN."
		echo "The key values will not be displayed."
		printf 'Reuse the existing Turnstile keys? [Y/n] ' >/dev/tty
		IFS= read -r TURNSTILE_ANSWER </dev/tty || TURNSTILE_ANSWER="y"
		case "${TURNSTILE_ANSWER,,}" in
			n|no)
				REUSE_TURNSTILE=0
				;;
		esac
	fi

	if [[ "$REUSE_TURNSTILE" == "1" ]]; then
		echo "[uzenet] Reusing existing Turnstile keys for $DOMAIN."
	else
		bash "$SCRIPT_DIR/configure-uzenet-turnstile.sh" \
			--env-file /etc/uzenet/api.env \
			--hostname "$DOMAIN" \
			--no-restart
	fi
elif [[ "$TURNSTILE_PROMPT" == "1" ]] && ! turnstile_is_configured; then
	if [[ -r /dev/tty && -w /dev/tty ]]; then
		echo
		echo "Web account recovery uses Cloudflare Turnstile to deter bots."
		echo "Have the widget's public site key and private secret key ready."
		printf 'Configure Turnstile now? [Y/n] ' >/dev/tty
		IFS= read -r TURNSTILE_ANSWER </dev/tty || TURNSTILE_ANSWER="n"
		case "${TURNSTILE_ANSWER,,}" in
			""|y|yes)
				bash "$SCRIPT_DIR/configure-uzenet-turnstile.sh" \
					--env-file /etc/uzenet/api.env \
					--hostname "$DOMAIN" \
					--no-restart
				;;
			*)
				echo "Turnstile skipped; web account recovery remains disabled."
				;;
		esac
	else
		echo "[uzenet] No interactive terminal; Turnstile configuration skipped."
	fi
fi

echo "[uzenet] Building and running regressions..."
make -C "$SCRIPT_DIR/uzenet-identity" clean all test
make -C "$SCRIPT_DIR/uzenet-room" clean all test
make -C "$SCRIPT_DIR/uzenet-radio" clean all test
make -C "$SCRIPT_DIR/uzenet-roms" clean all test
make -C "$SCRIPT_DIR/uzenet-lichess" clean all test
make -C "$SCRIPT_DIR/uzenet-phone" clean all test
make -C "$SCRIPT_DIR/uzenet-score" clean all test
make -C "$SCRIPT_DIR/uzenet-api" test
make -C "$SCRIPT_DIR/uzenet-site" test

install -m 0755 "$SCRIPT_DIR/uzenet-identity/uzenet-identity-server" \
	/usr/local/bin/uzenet-identity-server
install -m 0755 "$SCRIPT_DIR/uzenet-room/uzenet-room-server" \
	/usr/local/bin/uzenet-room-server
install -m 0755 "$SCRIPT_DIR/uzenet-room/queue_boot.py" /usr/local/bin/uzenet-queue-boot
install -d -m 0755 /usr/local/lib/uzenet-boot
install -m 0644 "$SCRIPT_DIR"/uzenet-room/boot/*.py /usr/local/lib/uzenet-boot/
install -m 0644 "$SCRIPT_DIR/uzenet-room/queue_boot.py" /usr/local/lib/uzenet-boot/queue_boot.py
install -m 0755 "$SCRIPT_DIR/uzenet-radio/uzenet-radio-server" \
	/usr/local/bin/uzenet-radio-server
install -m 0755 "$SCRIPT_DIR/uzenet-roms/uzenet-roms-server" \
	/usr/local/bin/uzenet-roms-server
install -m 0755 "$SCRIPT_DIR/uzenet-lichess/uzenet-lichess" \
	/usr/local/bin/uzenet-lichess
install -m 0755 "$SCRIPT_DIR/uzenet-phone/uzenet-phone-server" \
	/usr/local/bin/uzenet-phone-server
install -m 0755 "$SCRIPT_DIR/test-uzenet-radio-live.py" \
	/usr/local/sbin/uzenet-test-radio
install -m 0755 "$SCRIPT_DIR/uzenet-api/uzenet-account" \
	/usr/local/sbin/uzenet-account
install -m 0755 "$SCRIPT_DIR/uzenet-api/uzenet-enrollment" \
	/usr/local/sbin/uzenet-enrollment
install -m 0755 "$SCRIPT_DIR/uzenet-api/runtime_ca.py" \
	/usr/local/sbin/uzenet-runtime-pki
install -m 0755 "$SCRIPT_DIR/uzenet-api/geoip_enrich.py" \
	/usr/local/sbin/uzenet-geoip
install -m 0755 "$SCRIPT_DIR/configure-uzenet-turnstile.sh" \
	/usr/local/sbin/uzenet-configure-turnstile
install -o root -g root -m 0755 "$SCRIPT_DIR/uzenet-maintenance.py" \
	/usr/local/sbin/uzenet-maintenance
ln -sfn uzenet-maintenance /usr/local/sbin/uzenet-backup
ln -sfn uzenet-maintenance /usr/local/sbin/uzenet-restore
ln -sfn uzenet-maintenance /usr/local/sbin/uzenet-integrity

rsync -a --delete --exclude tests --exclude __pycache__ \
	"$SCRIPT_DIR/uzenet-api/" /opt/uzenet/uzenet-api/
install -m 0644 "$SCRIPT_DIR/uzenet-common/uzenet_preferences.py" /opt/uzenet/uzenet-api/uzenet_preferences.py
rsync -a --delete --exclude tests --exclude __pycache__ \
	"$SCRIPT_DIR/uzenet-score/" /opt/uzenet/uzenet-score/
rsync -a --delete --exclude test_registration_ui.py \
	"$SCRIPT_DIR/uzenet-site/" /opt/uzenet/uzenet-site/
chown -R root:root /opt/uzenet/uzenet-api /opt/uzenet/uzenet-score /opt/uzenet/uzenet-site
find /opt/uzenet/uzenet-api /opt/uzenet/uzenet-score /opt/uzenet/uzenet-site -type d -exec chmod 0755 {} +
find /opt/uzenet/uzenet-api /opt/uzenet/uzenet-score /opt/uzenet/uzenet-site -type f -exec chmod 0644 {} +
chmod 0755 /opt/uzenet/uzenet-score/server.py

runuser -u uzenet -- /bin/bash -c \
	'set -a; source /etc/uzenet/api.env; set +a; /usr/bin/python3 /opt/uzenet/uzenet-api/manage.py init'

# Runtime Room TLS has its own long-lived private root.  The public runtime root
# is distributed as CA index 1 in ESP-AT client_ca; public web TLS remains
# independent under Let's Encrypt.
# Never wipe an existing CA just because a leaf certificate is missing.
if [[ ! -s /etc/uzenet/runtime/runtime-ca.crt && ! -s /etc/uzenet/runtime/runtime-ca.key ]]; then
	echo "[uzenet] Generating stable Room/runtime CA..."
	rm -rf /etc/uzenet/runtime
	install -d -o root -g uzenet -m 0750 /etc/uzenet/runtime
	python3 "$SCRIPT_DIR/uzenet-api/runtime_ca.py" --base /etc/uzenet/runtime create --domain "$DOMAIN"
elif [[ ! -s /etc/uzenet/runtime/runtime-ca.crt || ! -s /etc/uzenet/runtime/runtime-ca.key ]]; then
	die "incomplete /etc/uzenet/runtime CA (one of runtime-ca.crt/key is missing); refusing to destroy root CA"
elif [[ ! -s /etc/uzenet/runtime/room-server.crt || ! -s /etc/uzenet/runtime/room-server.key ]]; then
	echo "[uzenet] Reissuing Room leaf certificate from existing runtime CA..."
	python3 "$SCRIPT_DIR/uzenet-api/runtime_ca.py" --base /etc/uzenet/runtime renew-server --domain "$DOMAIN"
fi
chown root:root /etc/uzenet/runtime/runtime-ca.key
chmod 0600 /etc/uzenet/runtime/runtime-ca.key
chown root:uzenet /etc/uzenet/runtime/runtime-ca.crt \
	/etc/uzenet/runtime/room-server.crt /etc/uzenet/runtime/room-server.key \
	/etc/uzenet/runtime/runtime.json
chmod 0640 /etc/uzenet/runtime/room-server.key
chmod 0644 /etc/uzenet/runtime/runtime-ca.crt /etc/uzenet/runtime/room-server.crt \
	/etc/uzenet/runtime/runtime.json

if [[ ! -s /etc/uzenet/enrollment/enroll-ca.crt && ! -s /etc/uzenet/enrollment/enroll-ca.key ]]; then
	echo "[uzenet] Generating dedicated UNTool enrollment CA..."
	rm -rf /etc/uzenet/enrollment
	install -d -o root -g uzenet -m 0750 /etc/uzenet/enrollment /etc/uzenet/runtime
	python3 "$SCRIPT_DIR/uzenet-api/enrollment_ca.py" create \
		--output /etc/uzenet/enrollment --domain "$DOMAIN" \
		--runtime-ca /etc/uzenet/runtime/runtime-ca.crt
elif [[ ! -s /etc/uzenet/enrollment/enroll-ca.crt || ! -s /etc/uzenet/enrollment/enroll-ca.key ]]; then
	die "incomplete /etc/uzenet/enrollment CA (one of enroll-ca.crt/key is missing); refusing to destroy enrollment root CA"
else
	if [[ ! -s /etc/uzenet/enrollment/enroll-server.crt || ! -s /etc/uzenet/enrollment/enroll-server.key ]]; then
		echo "[uzenet] Reissuing enrollment leaf certificate from existing enrollment CA..."
		python3 "$SCRIPT_DIR/uzenet-api/enrollment_ca.py" rotate-server \
			--output /etc/uzenet/enrollment --domain "$DOMAIN"
	fi
	# Non-destructively upgrade/rebuild the public ESP-AT V2 client_ca image.
	# The existing enrollment CA and TLS leaf are verified before anything is replaced.
	python3 "$SCRIPT_DIR/uzenet-api/enrollment_ca.py" refresh-client-ca \
		--output /etc/uzenet/enrollment --domain "$DOMAIN" \
		--runtime-ca /etc/uzenet/runtime/runtime-ca.crt
fi
chown root:root /etc/uzenet/enrollment/enroll-ca.key
chmod 0600 /etc/uzenet/enrollment/enroll-ca.key
chown root:uzenet /etc/uzenet/enrollment/enroll-server.key \
	/etc/uzenet/enrollment/enroll-server.crt \
	/etc/uzenet/enrollment/enroll-ca.crt \
	/etc/uzenet/enrollment/runtime-ca.crt \
	/etc/uzenet/enrollment/UZCA.BIN \
	/etc/uzenet/enrollment/enrollment.json
chmod 0640 /etc/uzenet/enrollment/enroll-server.key
chmod 0644 /etc/uzenet/enrollment/enroll-server.crt \
	/etc/uzenet/enrollment/enroll-ca.crt /etc/uzenet/enrollment/runtime-ca.crt \
	/etc/uzenet/enrollment/UZCA.BIN \
	/etc/uzenet/enrollment/enrollment.json

install_cert(){
	local live="/etc/letsencrypt/live/$DOMAIN"
	[[ -r "$live/fullchain.pem" ]] || die "missing $live/fullchain.pem"
	[[ -r "$live/privkey.pem" ]] || die "missing $live/privkey.pem"
	install -o root -g uzenet -m 0644 "$live/fullchain.pem" /etc/uzenet/server.crt
	install -o root -g uzenet -m 0640 "$live/privkey.pem" /etc/uzenet/server.key
}

if [[ "$SKIP_CERT" == "0" ]]; then
	cat >/etc/caddy/Caddyfile <<EOF
$HTTP_HOSTS {
	root * /var/www/letsencrypt
	file_server
}
EOF
	caddy validate --config /etc/caddy/Caddyfile
	systemctl enable --now caddy
	systemctl reload caddy
	certbot certonly --webroot --webroot-path /var/www/letsencrypt \
		--non-interactive --agree-tos --no-eff-email \
		--email "$CERT_EMAIL" --cert-name "$DOMAIN" --expand "${CERT_DOMAINS[@]}"
	install_cert

	install -d -m 0755 /etc/letsencrypt/renewal-hooks/deploy
	cat >/etc/letsencrypt/renewal-hooks/deploy/uzenet-cert <<EOF
#!/usr/bin/env bash
set -euo pipefail
install -o root -g uzenet -m 0644 /etc/letsencrypt/live/$DOMAIN/fullchain.pem /etc/uzenet/server.crt
install -o root -g uzenet -m 0640 /etc/letsencrypt/live/$DOMAIN/privkey.pem /etc/uzenet/server.key
systemctl try-reload-or-restart caddy.service
systemctl try-restart uzenet-packets.service || true
EOF
	chmod 0755 /etc/letsencrypt/renewal-hooks/deploy/uzenet-cert
else
	[[ -r /etc/uzenet/server.crt ]] || die "--skip-cert: /etc/uzenet/server.crt is missing"
	[[ -r /etc/uzenet/server.key ]] || die "--skip-cert: /etc/uzenet/server.key is missing"
	chown root:uzenet /etc/uzenet/server.crt /etc/uzenet/server.key
	chmod 0644 /etc/uzenet/server.crt
	chmod 0640 /etc/uzenet/server.key
fi

if [[ "$WWW_REDIRECT" == 1 ]]; then
	openssl x509 -in /etc/uzenet/server.crt -noout -checkhost "www.$DOMAIN" | grep -q 'does match' \
		|| die "The certificate must cover www.$DOMAIN before enabling --www"
fi
cat >/etc/caddy/Caddyfile <<EOF
$HTTP_HOSTS {
	handle /.well-known/acme-challenge/* {
		root * /var/www/letsencrypt
		file_server
	}
	# Public anonymous RUCAT3 ROM updater & live.bin over plain HTTP for ESP8266 Bootloader 6
	# (avoids mbedTLS heap/handshake overhead; strips any auth headers upstream).
	@updater_plain {
		method GET HEAD
		path /api/roms/updater/*
	}
	handle @updater_plain {
		reverse_proxy 127.0.0.1:5000 {
			header_up -Authorization
			header_up -Cookie
		}
	}
	handle {
		redir https://$DOMAIN{uri} permanent
	}
}

https://$DOMAIN {
	tls /etc/uzenet/server.crt /etc/uzenet/server.key
	encode zstd gzip
	header {
		Strict-Transport-Security "max-age=31536000"
		X-Content-Type-Options "nosniff"
		X-Frame-Options "DENY"
		Referrer-Policy "same-origin"
		Permissions-Policy "camera=(), microphone=(), geolocation=()"
		Cache-Control "no-cache, must-revalidate"
	}
	handle /api/* {
		reverse_proxy 127.0.0.1:5000
	}
	handle /tube/ws {
		reverse_proxy 127.0.0.1:8445
	}
	handle /emu_lobby/ws {
		reverse_proxy 127.0.0.1:43811
	}
	redir /emu_lobby /emu_lobby/
	handle {
		root * /opt/uzenet/uzenet-site
		file_server
	}
}
EOF
if [[ "$WWW_REDIRECT" == 1 ]]; then
	cat >>/etc/caddy/Caddyfile <<EOF

https://www.$DOMAIN {
	tls /etc/uzenet/server.crt /etc/uzenet/server.key
	redir https://$DOMAIN{uri} permanent
}
EOF
	printf '%s\n' "$DOMAIN" >/etc/uzenet/www-redirect
else
	rm -f /etc/uzenet/www-redirect
fi
caddy validate --config /etc/caddy/Caddyfile

cat >/etc/systemd/system/uzenet-identity.service <<'EOF'
[Unit]
Description=UzeNet Identity Service
After=local-fs.target

[Service]
Type=simple
User=uzenet
Group=uzenet
EnvironmentFile=/etc/uzenet/api.env
ExecStart=/usr/local/bin/uzenet-identity-server
UMask=0007
NoNewPrivileges=true
PrivateTmp=true
ProtectHome=true
ProtectSystem=strict
ReadWritePaths=/run/uzenet /var/lib/uzenet
RestrictSUIDSGID=true
Restart=on-failure
RestartSec=2
SyslogIdentifier=uzenet-identity

[Install]
WantedBy=multi-user.target
EOF

cat >/etc/systemd/system/uzenet-room.service <<'EOF'
[Unit]
Description=UzeNet Room Server
Wants=network-online.target
After=network-online.target uzenet-identity.service
Requires=uzenet-identity.service

[Service]
Type=simple
User=uzenet
Group=uzenet
# Optional public endpoint override for servers behind NAT (including Lightsail).
EnvironmentFile=-/etc/uzenet/room-network.env
ExecStart=/usr/local/bin/uzenet-room-server
UMask=0007
NoNewPrivileges=true
PrivateTmp=true
ProtectHome=true
ProtectSystem=strict
ReadWritePaths=/run/uzenet /var/lib/uzenet/boot /var/lib/uzenet/preferences
SupplementaryGroups=uzenet-preferences
RestrictSUIDSGID=true
Restart=on-failure
RestartSec=2
SyslogIdentifier=uzenet-room

[Install]
WantedBy=multi-user.target
EOF

cat >/etc/systemd/system/uzenet-radio.service <<'EOF'
[Unit]
Description=UzeNet Radio Sidecar
Wants=network-online.target
After=network-online.target uzenet-room.service
Requires=uzenet-room.service

[Service]
Type=simple
User=uzenet
Group=uzenet
WorkingDirectory=/var/lib/uzenet-radio
ExecStart=/usr/local/bin/uzenet-radio-server
UMask=0007
NoNewPrivileges=true
PrivateTmp=true
ProtectHome=true
ProtectSystem=strict
ReadWritePaths=/run/uzenet /var/lib/uzenet-radio /var/lib/uzenet/preferences
SupplementaryGroups=uzenet-preferences
RestrictSUIDSGID=true
Restart=on-failure
RestartSec=2
SyslogIdentifier=uzenet-radio
StandardOutput=journal
StandardError=journal

[Install]
WantedBy=multi-user.target
EOF

cat >/etc/systemd/system/uzenet-score.service <<'EOF'
[Unit]
Description=UzeNet score/high-score/Elo sidecar
After=uzenet-room.service uzenet-api.service
Requires=uzenet-room.service uzenet-api.service

[Service]
Type=simple
User=uzenet
Group=uzenet
WorkingDirectory=/opt/uzenet/uzenet-score
Environment=PYTHONUNBUFFERED=1
Environment=UZENET_DB_PATH=/var/lib/uzenet/accounts.db
Environment=UZENET_ROOM_SOCKET=/run/uzenet/room.sock
ExecStart=/usr/bin/python3 /opt/uzenet/uzenet-score/server.py
UMask=0077
NoNewPrivileges=true
PrivateTmp=true
ProtectHome=true
ProtectSystem=strict
ReadWritePaths=/run/uzenet /var/lib/uzenet
RestrictSUIDSGID=true
Restart=on-failure
RestartSec=2
SyslogIdentifier=uzenet-score
StandardOutput=journal
StandardError=journal

[Install]
WantedBy=multi-user.target
EOF

cat >/etc/systemd/system/uzenet-roms.service <<'EOF'
[Unit]
Description=UzeNet Official ROM Updater Sidecar
After=uzenet-room.service uzenet-api.service
Requires=uzenet-room.service

[Service]
Type=simple
User=uzenet
Group=uzenet
Environment=UZENET_DB_PATH=/var/lib/uzenet/accounts.db
Environment=UZENET_ROM_DIR=/var/lib/uzenet/roms
Environment=UZENET_ROMS_STATUS_PATH=/run/uzenet/roms-status.json
ExecStart=/usr/local/bin/uzenet-roms-server
UMask=0027
NoNewPrivileges=true
PrivateTmp=true
ProtectHome=true
ProtectSystem=strict
ReadWritePaths=/run/uzenet
RestrictSUIDSGID=true
Restart=on-failure
RestartSec=2
SyslogIdentifier=uzenet-roms
StandardOutput=journal
StandardError=journal

[Install]
WantedBy=multi-user.target
EOF

cat >/etc/systemd/system/uzenet-lichess.service <<'EOF'
[Unit]
Description=UzeNet Lichess Sidecar
Wants=network-online.target
After=network-online.target uzenet-room.service
Requires=uzenet-room.service

[Service]
Type=simple
User=uzenet
Group=uzenet
EnvironmentFile=/etc/uzenet/api.env
ExecStart=/usr/local/bin/uzenet-lichess
UMask=0077
NoNewPrivileges=true
PrivateTmp=true
ProtectHome=true
ProtectSystem=strict
ReadWritePaths=/run/uzenet /var/lib/uzenet
RestrictSUIDSGID=true
Restart=on-failure
RestartSec=2
SyslogIdentifier=uzenet-lichess
StandardOutput=journal
StandardError=journal

[Install]
WantedBy=multi-user.target
EOF

if [ ! -e /etc/uzenet/phone.env ]; then
	cat >/etc/uzenet/phone.env <<'EOF'
# Optional overrides for uzenet-phone-server.
# Shared VoIP.ms trunk credentials and daily quotas are configured in /admin/
# and stored encrypted in /var/lib/uzenet/accounts.db.
# UZENET_PHONE_PUBLIC_IP defaults to UZENET_UN_RELAY_IPV4 from room-network.env.
#UZENET_PHONE_PUBLIC_IP=
#UZENET_PHONE_UDP_PORT=57431
#UZENET_PHONE_COOLDOWN_SEC=5
EOF
	chown root:uzenet /etc/uzenet/phone.env
	chmod 0640 /etc/uzenet/phone.env
fi

cat >/etc/systemd/system/uzenet-phone.service <<'EOF'
[Unit]
Description=UzeNet Phone SIP/VoIP Gateway
Wants=network-online.target
After=network-online.target uzenet-room.service
Requires=uzenet-room.service

[Service]
Type=simple
User=uzenet
Group=uzenet
EnvironmentFile=/etc/uzenet/api.env
EnvironmentFile=-/etc/uzenet/room-network.env
EnvironmentFile=-/etc/uzenet/phone.env
ExecStart=/usr/local/bin/uzenet-phone-server
UMask=0077
NoNewPrivileges=true
PrivateTmp=true
ProtectHome=true
ProtectSystem=strict
ReadWritePaths=/run/uzenet /var/lib/uzenet
RestrictSUIDSGID=true
Restart=on-failure
RestartSec=2
SyslogIdentifier=uzenet-phone
StandardOutput=journal
StandardError=journal

[Install]
WantedBy=multi-user.target
EOF

cat >/etc/systemd/system/uzenet-enroll.service <<'EOF'
[Unit]
Description=UzeNet UNTool Invitation Enrollment
Wants=network-online.target
After=network-online.target uzenet-identity.service
Requires=uzenet-identity.service

[Service]
Type=simple
User=uzenet
Group=uzenet
WorkingDirectory=/opt/uzenet/uzenet-api
EnvironmentFile=/etc/uzenet/api.env
Environment=PYTHONUNBUFFERED=1
Environment=UZENET_ENROLL_PORT=34568
Environment=UZENET_ENROLL_BUNDLE_DIR=/var/lib/uzenet/enrollments
Environment=UZENET_ENROLL_TLS_CERT=/etc/uzenet/enrollment/enroll-server.crt
Environment=UZENET_ENROLL_TLS_KEY=/etc/uzenet/enrollment/enroll-server.key
Environment=UZENET_DEVICE_CERT_VALID_DAYS=7305
ExecStart=/usr/bin/python3 /opt/uzenet/uzenet-api/uzenet-enroll-server.py
UMask=0077
NoNewPrivileges=true
PrivateTmp=true
ProtectHome=true
ProtectSystem=strict
ReadWritePaths=/var/lib/uzenet
RestrictSUIDSGID=true
Restart=on-failure
RestartSec=2
SyslogIdentifier=uzenet-enroll

[Install]
WantedBy=multi-user.target
EOF

# Root-CA rotation overlap. This service is intentionally not enabled; the
# lifecycle tool starts it only while /etc/uzenet/enrollment-next is being
# distributed. Old UNTool media continue to use 34568 while new media can
# authenticate the replacement root on 34569.
cat >/etc/systemd/system/uzenet-enroll-bridge.service <<'EOF'
[Unit]
Description=UzeNet UNTool Enrollment CA Rotation Bridge
Wants=network-online.target
After=network-online.target uzenet-identity.service
Requires=uzenet-identity.service
ConditionPathExists=/etc/uzenet/enrollment-next/enroll-server.crt

[Service]
Type=simple
User=uzenet
Group=uzenet
WorkingDirectory=/opt/uzenet/uzenet-api
EnvironmentFile=/etc/uzenet/api.env
Environment=PYTHONUNBUFFERED=1
Environment=UZENET_ENROLL_PORT=34569
Environment=UZENET_ENROLL_BUNDLE_DIR=/var/lib/uzenet/enrollments
Environment=UZENET_ENROLL_TLS_CERT=/etc/uzenet/enrollment-next/enroll-server.crt
Environment=UZENET_ENROLL_TLS_KEY=/etc/uzenet/enrollment-next/enroll-server.key
Environment=UZENET_DEVICE_CERT_VALID_DAYS=7305
ExecStart=/usr/bin/python3 /opt/uzenet/uzenet-api/uzenet-enroll-server.py
UMask=0077
NoNewPrivileges=true
PrivateTmp=true
ProtectHome=true
ProtectSystem=strict
ReadWritePaths=/var/lib/uzenet
RestrictSUIDSGID=true
Restart=on-failure
RestartSec=2
SyslogIdentifier=uzenet-enroll-bridge
EOF

cat >/etc/systemd/system/uzenet-runtime-cert-renew.service <<'EOF'
[Unit]
Description=Renew UzeNet Room TLS leaf under stable runtime root

[Service]
Type=oneshot
ExecStart=/usr/local/sbin/uzenet-runtime-pki --base /etc/uzenet/runtime renew-server --if-within-days 60 --restart-service uzenet-room.service
EOF

cat >/etc/systemd/system/uzenet-runtime-cert-renew.timer <<'EOF'
[Unit]
Description=Check UzeNet Room runtime TLS leaf lifetime

[Timer]
OnBootSec=20min
OnUnitActiveSec=7d
RandomizedDelaySec=6h
Persistent=true
Unit=uzenet-runtime-cert-renew.service

[Install]
WantedBy=timers.target
EOF

cat >/etc/systemd/system/uzenet-enrollment-cert-renew.service <<'EOF'
[Unit]
Description=Renew UzeNet enrollment TLS leaf when approaching expiry

[Service]
Type=oneshot
ExecStart=/usr/local/sbin/uzenet-enrollment renew-server --if-within-days 60
EOF

cat >/etc/systemd/system/uzenet-enrollment-cert-renew.timer <<'EOF'
[Unit]
Description=Check UzeNet enrollment TLS leaf lifetime

[Timer]
OnBootSec=15min
OnUnitActiveSec=7d
RandomizedDelaySec=6h
Persistent=true
Unit=uzenet-enrollment-cert-renew.service

[Install]
WantedBy=timers.target
EOF

cat >/etc/systemd/system/uzenet-api.service <<EOF
[Unit]
Description=UzeNet account API
Wants=network-online.target
After=network-online.target

[Service]
Type=simple
User=uzenet
Group=uzenet
WorkingDirectory=/opt/uzenet/uzenet-api
EnvironmentFile=/etc/uzenet/api.env
Environment=PYTHONUNBUFFERED=1
ExecStart=$GUNICORN_BIN -c gunicorn.conf.py app:app
UMask=0077
NoNewPrivileges=true
PrivateTmp=true
ProtectHome=true
ProtectSystem=strict
ReadWritePaths=/var/lib/uzenet
RestrictSUIDSGID=true
Restart=on-failure
RestartSec=2
SyslogIdentifier=uzenet-api

[Install]
WantedBy=multi-user.target
EOF

cat >/etc/systemd/system/uzenet-directory.service <<'EOF'
[Unit]
Description=Check public UzeNet server directory
After=network-online.target uzenet-api.service
Wants=network-online.target

[Service]
Type=oneshot
User=uzenet
Group=uzenet
EnvironmentFile=/etc/uzenet/api.env
WorkingDirectory=/opt/uzenet/uzenet-api
ExecStart=/usr/bin/python3 /opt/uzenet/uzenet-api/server_directory.py
TimeoutStartSec=300
UMask=0077
NoNewPrivileges=true
PrivateTmp=true
ProtectHome=true
ProtectSystem=strict
ReadWritePaths=/var/lib/uzenet
RestrictSUIDSGID=true
EOF

cat >/etc/systemd/system/uzenet-directory.timer <<'EOF'
[Unit]
Description=Refresh public UzeNet server directory

[Timer]
OnBootSec=30s
OnUnitInactiveSec=60s
Unit=uzenet-directory.service

[Install]
WantedBy=timers.target
EOF

cat >/etc/systemd/system/uzenet-geoip.service <<'EOF'
[Unit]
Description=Enrich UzeNet security audit IP addresses
Wants=network-online.target
After=network-online.target uzenet-api.service

[Service]
Type=oneshot
User=uzenet
Group=uzenet
EnvironmentFile=/etc/uzenet/api.env
ExecStart=/usr/local/sbin/uzenet-geoip --limit 25
UMask=0077
NoNewPrivileges=true
PrivateTmp=true
ProtectHome=true
ProtectSystem=strict
ReadWritePaths=/var/lib/uzenet
RestrictSUIDSGID=true
SyslogIdentifier=uzenet-geoip
EOF

cat >/etc/systemd/system/uzenet-geoip.timer <<'EOF'
[Unit]
Description=Periodically enrich UzeNet security audit IP addresses

[Timer]
OnBootSec=3min
OnUnitActiveSec=1h
RandomizedDelaySec=10min
Persistent=true
Unit=uzenet-geoip.service

[Install]
WantedBy=timers.target
EOF

systemctl daemon-reload
systemctl enable uzenet-identity.service
systemctl enable uzenet-room.service
systemctl enable uzenet-radio.service
systemctl enable uzenet-score.service
systemctl enable uzenet-roms.service
systemctl enable uzenet-lichess.service
systemctl enable uzenet-phone.service
systemctl enable uzenet-api.service
systemctl enable uzenet-enroll.service
systemctl enable uzenet-enrollment-cert-renew.timer
systemctl enable uzenet-runtime-cert-renew.timer
systemctl enable uzenet-directory.timer
systemctl enable uzenet-geoip.timer
systemctl enable caddy.service

# `enable --now` does not restart an already-running service. Restart every
# service explicitly so reruns load replaced binaries and updated EnvironmentFile
# values such as newly configured Turnstile keys.
systemctl restart uzenet-identity.service
systemctl restart uzenet-room.service
systemctl restart uzenet-radio.service
# Start the new API before the ROM sidecar so AccountStore schema migrations
# (including official_roms.build) are complete before updater queries arrive.
systemctl restart uzenet-api.service
systemctl restart uzenet-score.service
systemctl restart uzenet-enroll.service
systemctl restart uzenet-enrollment-cert-renew.timer
systemctl restart uzenet-runtime-cert-renew.timer
systemctl restart uzenet-roms.service
systemctl restart uzenet-lichess.service
systemctl restart uzenet-phone.service
systemctl restart uzenet-directory.timer
systemctl restart uzenet-geoip.timer
systemctl restart caddy.service

for service in \
	uzenet-identity.service \
	uzenet-room.service \
	uzenet-radio.service \
	uzenet-score.service \
	uzenet-roms.service \
	uzenet-lichess.service \
	uzenet-phone.service \
	uzenet-api.service \
	uzenet-enroll.service \
	uzenet-enrollment-cert-renew.timer \
	uzenet-runtime-cert-renew.timer \
	uzenet-directory.timer \
	uzenet-geoip.timer \
	caddy.service; do
	systemctl is-active --quiet "$service" \
		|| die "$service did not become active"
done

TURNSTILE_EXPECTED=0
turnstile_is_configured && TURNSTILE_EXPECTED=1
python3 - "$TURNSTILE_EXPECTED" <<'PY'
import json
import sys
import time
import urllib.error
import urllib.request

turnstile_expected = sys.argv[1] == "1"
last_error = None
for _ in range(20):
    try:
        with urllib.request.urlopen(
            "http://127.0.0.1:5000/api/config", timeout=2
        ) as response:
            config = json.load(response)
        break
    except (OSError, ValueError, urllib.error.URLError) as error:
        last_error = error
        time.sleep(0.25)
else:
    raise SystemExit(f"ERROR: local registration API check failed: {last_error}")

if config.get("registration_mode") != "invite":
    raise SystemExit("ERROR: production registration mode is not invite")
if config.get("registration_available"):
    raise SystemExit("ERROR: public self-registration must be disabled in invite mode")
if turnstile_expected:
    if not config.get("recovery_available") or not config.get("turnstile_sitekey"):
        raise SystemExit("ERROR: Turnstile is configured but account recovery is unavailable")
elif config.get("recovery_available"):
    raise SystemExit("ERROR: running API recovery state does not match api.env")
print("[uzenet] Local API verified (invite-only enrollment).")
PY

if ! python3 - "$DOMAIN" <<'PY'
import http.client
import json
import ssl
import sys

domain = sys.argv[1]
try:
    connection = http.client.HTTPSConnection(
        domain, 443, timeout=3, context=ssl.create_default_context()
    )
    connection.request("GET", "/api/config")
    response = connection.getresponse()
    json.load(response)
    if response.status != 200:
        raise RuntimeError
except Exception:
    raise SystemExit(1)
finally:
    try:
        connection.close()
    except Exception:
        pass
PY
then
	echo
	echo "NOTICE: https://$DOMAIN is not reachable from this server."
	echo "External access may still work; the router may lack NAT loopback."
	echo "For LAN clients, configure split DNS:"
	echo "  $DOMAIN -> this server's LAN address"
	echo "A client-side test can temporarily bypass the router with:"
	echo "  curl --resolve $DOMAIN:443:SERVER_LAN_IP https://$DOMAIN/api/config"
fi

echo
echo "UzeNet installed for $DOMAIN."
if turnstile_is_configured; then
	echo "Public self-registration is disabled; UNTool/forum invitation enrollment is enabled."
else
	echo "Public self-registration is disabled. Configure Turnstile for web recovery if desired:"
	echo "  sudo uzenet-configure-turnstile"
fi
echo "Forum-approved users enter their invitation code in UNTool."
echo
echo "Account administration:"
echo "  sudo uzenet-account list"
echo "  sudo uzenet-account invite DISPLAY_NAME        # PM the one-time code"
echo "  sudo uzenet-account invites"
echo "  sudo uzenet-account invite-revoke INVITE_ID"
echo "  sudo uzenet-account make-founder DISPLAY_NAME   # bootstrap founder"
echo "  sudo uzenet-account grant DISPLAY_NAME admin.access"
echo "  sudo uzenet-account logins --limit 100"
echo "  sudo uzenet-account audit --limit 100"
echo "GeoIP enrichment:"
echo "  sudo systemctl start uzenet-geoip.service"
echo "  systemctl status uzenet-geoip.timer --no-pager"
echo "Live Radio test (after creating a code on the Account page):"
echo "  uzenet-test-radio --host $DOMAIN --code YOUR8DIGITCODE"
echo "Lichess setup:"
echo "  Sign in at https://$DOMAIN/account.html and paste a board:play token."
echo "  Optional shared fallback: sudo uzenet-account lichess-default set"
echo "  Shared fallback games are casual and limited to one at a time."
echo "  Lichess uses Room tunnel 6 and needs no additional forwarded port."
echo "UzeNet Phone (SIP / VoIP.ms) setup:"
echo "  Configure shared VoIP.ms trunk & daily quota at https://$DOMAIN/admin/."
echo "  Registered users may also add their own SIP credentials at https://$DOMAIN/account.html."
echo "  Forward UDP port 57431 for UzeNet Voice media (control uses Room tunnel 12)."
echo "UzenetTube YouTube cookies (optional on residential IPs; needed on cloud/datacenter IPs):"
echo "  Export youtube.com cookies in Netscape cookies.txt format, then run:"
echo "  sudo install -o root -g uzenet -m 0640 cookies.txt /etc/uzenet/tube-cookies.txt"
echo "  (No restart required; demo reels, YouTube search, and thumbnails work without cookies.)"
echo
echo "Router forwards needed:"
echo "  UDP 8444  -> this server UDP 8444 (UzenetTube UMX1 direct hardware/native client)"
echo "  TCP 34567 -> this server TCP 34567"
echo "  TCP 34568 -> this server TCP 34568 (one-time UNTool enrollment)"
echo "  TCP 34569 -> only during an enrollment root-CA rotation overlap"
echo "  UDP 34567 -> this server UDP 34567 (gameplay; Radio itself does not need it)"
echo "  TCP 443   -> this server TCP 443 (account/recovery website)"
echo "  TCP 80    -> this server TCP 80 (HTTPS certificate issuance/renewal)"

echo "  UZCA.BIN for UNTool: /etc/uzenet/enrollment/UZCA.BIN"
echo "  Enrollment PKI status: sudo uzenet-enrollment status"
echo "  Room runtime PKI status: sudo uzenet-runtime-pki --base /etc/uzenet/runtime status"

# Install the optional browser relay when the source bundle includes it.
if [[ -f "$SCRIPT_DIR/uzenet-browser/install.sh" ]]; then
    bash "$SCRIPT_DIR/uzenet-browser/install.sh"
fi

# Install the optional UzenetTube streaming sidecar (UMX1 UDP + /tube/ws bridge + cookies setup).
if [[ -f "$SCRIPT_DIR/client-programs/UzenetTube/install-uzenet-tube.sh" ]]; then
    bash "$SCRIPT_DIR/client-programs/UzenetTube/install-uzenet-tube.sh"
fi
