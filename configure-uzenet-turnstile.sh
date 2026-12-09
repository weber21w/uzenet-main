#!/usr/bin/env bash
set -euo pipefail

ENV_FILE="/etc/uzenet/api.env"
HOSTNAME=""
SITEKEY=""
SECRET_FILE=""
NO_RESTART=0

usage(){
	cat <<'EOF'
Usage:
  sudo uzenet-configure-turnstile [options]

Interactively configures Cloudflare Turnstile for UzeNet web recovery. The
secret-key prompt is hidden and the key is stored only in /etc/uzenet/api.env.

Options:
  --hostname HOSTNAME    Expected Turnstile hostname
                         (default: current UZENET_TURNSTILE_HOSTNAME)
  --sitekey KEY          Public site key for unattended configuration
  --secret-file PATH     Read the private secret from PATH
  --env-file PATH        Configuration file (default: /etc/uzenet/api.env)
  --no-restart           Do not restart uzenet-api after updating the file
  -h, --help             Show this help

For unattended use, --sitekey and --secret-file must be supplied together.
Putting the secret directly on a command line is intentionally unsupported.
EOF
}

die(){
	echo "ERROR: $*" >&2
	exit 1
}

env_value(){
	local key="$1"
	local line
	while IFS= read -r line || [[ -n "$line" ]]; do
		if [[ "$line" == "$key="* ]]; then
			printf '%s' "${line#*=}"
			return 0
		fi
	done <"$ENV_FILE"
	return 1
}

valid_key(){
	[[ "$1" =~ ^[A-Za-z0-9._-]{10,256}$ ]]
}

write_config(){
	local sitekey="$1"
	local secret="$2"
	local hostname="$3"
	local temp line
	local found_sitekey=0
	local found_secret=0
	local found_hostname=0

	umask 0077
	temp="$(mktemp "${ENV_FILE}.tmp.XXXXXX")"
	while IFS= read -r line || [[ -n "$line" ]]; do
		case "$line" in
			UZENET_TURNSTILE_SITEKEY=*)
				printf 'UZENET_TURNSTILE_SITEKEY=%s\n' "$sitekey"
				found_sitekey=1
				;;
			UZENET_TURNSTILE_SECRET=*)
				printf 'UZENET_TURNSTILE_SECRET=%s\n' "$secret"
				found_secret=1
				;;
			UZENET_TURNSTILE_HOSTNAME=*)
				printf 'UZENET_TURNSTILE_HOSTNAME=%s\n' "$hostname"
				found_hostname=1
				;;
			*)
				printf '%s\n' "$line"
				;;
		esac
	done <"$ENV_FILE" >"$temp"

	[[ "$found_sitekey" == "1" ]] \
		|| printf 'UZENET_TURNSTILE_SITEKEY=%s\n' "$sitekey" >>"$temp"
	[[ "$found_secret" == "1" ]] \
		|| printf 'UZENET_TURNSTILE_SECRET=%s\n' "$secret" >>"$temp"
	[[ "$found_hostname" == "1" ]] \
		|| printf 'UZENET_TURNSTILE_HOSTNAME=%s\n' "$hostname" >>"$temp"

	if [[ "$(id -u)" == "0" ]]; then
		if getent group uzenet >/dev/null 2>&1; then
			chown root:uzenet "$temp"
		else
			chown root:root "$temp"
		fi
	fi
	chmod 0640 "$temp"
	mv -f "$temp" "$ENV_FILE"
}

while [[ $# -gt 0 ]]; do
	case "$1" in
		--hostname)
			[[ $# -ge 2 ]] || die "--hostname needs a value"
			HOSTNAME="$2"
			shift 2
			;;
		--sitekey)
			[[ $# -ge 2 ]] || die "--sitekey needs a value"
			SITEKEY="$2"
			shift 2
			;;
		--secret-file)
			[[ $# -ge 2 ]] || die "--secret-file needs a value"
			SECRET_FILE="$2"
			shift 2
			;;
		--env-file)
			[[ $# -ge 2 ]] || die "--env-file needs a value"
			ENV_FILE="$2"
			shift 2
			;;
		--no-restart)
			NO_RESTART=1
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

if [[ "$ENV_FILE" == "/etc/uzenet/api.env" && "$(id -u)" != "0" ]]; then
	SUDO_ARGS=("$0" --env-file "$ENV_FILE")
	[[ -z "$HOSTNAME" ]] || SUDO_ARGS+=(--hostname "$HOSTNAME")
	[[ -z "$SITEKEY" ]] || SUDO_ARGS+=(--sitekey "$SITEKEY")
	[[ -z "$SECRET_FILE" ]] || SUDO_ARGS+=(--secret-file "$SECRET_FILE")
	[[ "$NO_RESTART" == "0" ]] || SUDO_ARGS+=(--no-restart)
	exec sudo "${SUDO_ARGS[@]}"
fi

[[ -f "$ENV_FILE" ]] || die "configuration file not found: $ENV_FILE"
[[ -w "$ENV_FILE" ]] || die "configuration file is not writable: $ENV_FILE"

if [[ -z "$HOSTNAME" ]]; then
	HOSTNAME="$(env_value UZENET_TURNSTILE_HOSTNAME || true)"
fi
[[ -n "$HOSTNAME" ]] || die "--hostname is required"
[[ "$HOSTNAME" =~ ^[A-Za-z0-9]([A-Za-z0-9.-]*[A-Za-z0-9])?$ ]] \
	|| die "invalid Turnstile hostname"
HOSTNAME="${HOSTNAME,,}"

if [[ -n "$SITEKEY" || -n "$SECRET_FILE" ]]; then
	[[ -n "$SITEKEY" && -n "$SECRET_FILE" ]] \
		|| die "--sitekey and --secret-file must be supplied together"
	[[ -r "$SECRET_FILE" ]] || die "cannot read secret file: $SECRET_FILE"
	TURNSTILE_SECRET="$(<"$SECRET_FILE")"
else
	[[ -r /dev/tty && -w /dev/tty ]] \
		|| die "interactive terminal unavailable; use --sitekey and --secret-file"
	while :; do
		printf 'Cloudflare Turnstile site key: ' >/dev/tty
		IFS= read -r SITEKEY </dev/tty || die "site-key input was cancelled"
		if valid_key "$SITEKEY"; then
			break
		fi
		echo "Site key has an unexpected format; please try again." >/dev/tty
	done
	while :; do
		printf 'Cloudflare Turnstile secret key (input hidden): ' >/dev/tty
		IFS= read -rs TURNSTILE_SECRET </dev/tty \
			|| die "secret-key input was cancelled"
		printf '\n' >/dev/tty
		if valid_key "$TURNSTILE_SECRET"; then
			break
		fi
		echo "Secret key has an unexpected format; please try again." >/dev/tty
	done
fi

valid_key "$SITEKEY" || die "site key has an unexpected format"
valid_key "$TURNSTILE_SECRET" || die "secret key has an unexpected format"

write_config "$SITEKEY" "$TURNSTILE_SECRET" "$HOSTNAME"
unset TURNSTILE_SECRET

if [[ "$NO_RESTART" == "0" ]] \
	&& systemctl cat uzenet-api.service >/dev/null 2>&1; then
	systemctl restart uzenet-api.service
fi

echo "Turnstile configured for $HOSTNAME."
if [[ "$NO_RESTART" == "0" ]]; then
	echo "Registration status: https://$HOSTNAME/api/config"
fi
