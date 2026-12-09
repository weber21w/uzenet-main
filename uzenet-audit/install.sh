#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
getent group uzenet-audit >/dev/null || groupadd --system uzenet-audit
id uzenet-audit >/dev/null 2>&1 || useradd --system --gid uzenet-audit --no-create-home --shell /usr/sbin/nologin uzenet-audit
install -d -m 0755 /opt/uzenet/uzenet-audit /etc/uzenet
install -m 0644 collector.py auditctl.py /opt/uzenet/uzenet-audit/
if [[ ! -f /etc/uzenet/audit.json ]]; then install -m 0644 audit.json /etc/uzenet/audit.json; fi
storage=$(python3 -c 'import sys;sys.path.insert(0,"/opt/uzenet/uzenet-audit");from collector import config;print(config("/etc/uzenet/audit.json")["storage_directory"])')
install -d -o uzenet-audit -g uzenet-audit -m 0700 "$storage"
install -m 0644 uzenet-audit.service /etc/systemd/system/
systemctl daemon-reload
systemctl enable --now uzenet-audit
# Instrumented services opt in separately, after their binaries/modules are installed.
