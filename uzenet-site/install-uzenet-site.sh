#!/usr/bin/env bash
set -euo pipefail

SERVICE_NAME="uzenet-site"
DEPLOY_ROOT="/opt/uzenet"
DEPLOY_SITE="${DEPLOY_ROOT}/uzenet-site"
DOMAIN="${UZENET_DOMAIN:-}"

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

die(){
	echo "ERROR: $*" >&2
	exit 1
}

need(){
	command -v "$1" >/dev/null 2>&1 || die "missing '$1' (run ${REPO_ROOT}/install-dependencies.sh)"
}

if [[ "$(id -u)" != "0" ]]; then
	exec sudo bash "$0" "$@"
fi

[[ -d "${REPO_ROOT}/uzenet-site" ]] || die "missing ${REPO_ROOT}/uzenet-site"

need rsync
need caddy
need systemctl

if [[ -z "$DOMAIN" ]]; then
	echo "UZENET_DOMAIN not set."
	echo "Enter a domain for automatic HTTPS, or leave blank for HTTP on :80."
	read -r -p "UZENET_DOMAIN: " DOMAIN
	[[ -n "$DOMAIN" ]] || DOMAIN=":80"
fi

echo "[${SERVICE_NAME}] Deploying static site to ${DEPLOY_SITE}..."
mkdir -p "${DEPLOY_SITE}"
rsync -a --delete --exclude /try/roms/ "${REPO_ROOT}/uzenet-site/" "${DEPLOY_SITE}/"
chmod -R a+rX "${DEPLOY_SITE}"

echo "[${SERVICE_NAME}] Writing /etc/caddy/Caddyfile..."
if [[ -f /etc/caddy/Caddyfile && ! -f /etc/caddy/Caddyfile.bak ]]; then
	cp -f /etc/caddy/Caddyfile /etc/caddy/Caddyfile.bak || true
fi

cat >/etc/caddy/Caddyfile <<EOF
# Managed by ${SERVICE_NAME}
${DOMAIN} {

	encode zstd gzip

	@embed {
		path /try/embed.html
	}
	@not_embed {
		not path /try/embed.html
	}
	header @not_embed {
		X-Frame-Options "DENY"
		Content-Security-Policy "frame-ancestors 'none'"
	}
	header @embed {
		Content-Security-Policy "frame-ancestors 'self' https://uzebox.org https://www.uzebox.org http://uzebox.org http://www.uzebox.org"
	}

	handle /api/* {
		reverse_proxy 127.0.0.1:5000
	}

	handle {
		root * ${DEPLOY_SITE}
		file_server
	}
}
EOF

echo "[${SERVICE_NAME}] Enabling and reloading Caddy..."
systemctl enable --now caddy
systemctl reload caddy || systemctl restart caddy

echo "[${SERVICE_NAME}] Done. Domain=${DOMAIN} Site=${DEPLOY_SITE}"
