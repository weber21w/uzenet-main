#!/usr/bin/env bash
set -euo pipefail

echo "=== uzenet-lichess Service Status ==="

if systemctl is-active --quiet uzenet-lichess; then
	echo "Service:    active (running)"
else
	echo "Service:    inactive"
fi

if systemctl is-enabled --quiet uzenet-lichess; then
	echo "Enabled:    yes"
else
	echo "Enabled:    no"
fi

echo
echo "Binary (/usr/local/bin/uzenet-lichess):" \
     $( [ -x /usr/local/bin/uzenet-lichess ] && echo "present" || echo "missing" )
echo "Room socket (/run/uzenet/room.sock):" \
     $( [ -S /run/uzenet/room.sock ] && echo "present" || echo "not found" )
echo "Shared env (/etc/uzenet/api.env):" \
     $( [ -f /etc/uzenet/api.env ] && echo "present" || echo "missing" )
echo "Account DB (/var/lib/uzenet/accounts.db):" \
     $( [ -f /var/lib/uzenet/accounts.db ] && echo "present" || echo "missing" )

echo
echo "The service connects to uzenet-room as tunnel 6; it does not listen publicly."
