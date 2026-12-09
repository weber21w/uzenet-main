#!/usr/bin/env python3
from __future__ import annotations

import argparse
import ipaddress
import json
import os
from pathlib import Path
import sys
import time
from urllib.error import HTTPError, URLError
from urllib.parse import quote
from urllib.request import Request, urlopen


HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
INSTALLED_API = Path("/opt/uzenet/uzenet-api")
if INSTALLED_API.is_dir():
    sys.path.insert(0, str(INSTALLED_API))

from account_store import AccountStore  # noqa: E402


DEFAULT_ENDPOINT = "https://ipwho.is/{ip}"
MAX_RESPONSE_BYTES = 64 * 1024


def _text(value, limit: int = 160) -> str | None:
    if value is None:
        return None
    normalized = str(value).strip()
    return normalized[:limit] or None


def lookup_ip(remote_ip: str, endpoint: str = DEFAULT_ENDPOINT) -> dict:
    checked_at = int(time.time())
    try:
        address = ipaddress.ip_address(remote_ip)
    except ValueError:
        return {
            "status": "error",
            "checked_at": checked_at,
            "error": "invalid IP address",
        }

    if not address.is_global:
        return {"status": "private", "checked_at": checked_at}

    url = endpoint.replace("{ip}", quote(str(address), safe=""))
    request = Request(
        url,
        headers={
            "Accept": "application/json",
            "User-Agent": "UzeNet-GeoIP/1.0",
        },
    )
    try:
        with urlopen(request, timeout=5) as response:
            raw = response.read(MAX_RESPONSE_BYTES + 1)
        if len(raw) > MAX_RESPONSE_BYTES:
            raise ValueError("GeoIP response was too large")
        payload = json.loads(raw.decode("utf-8"))
        if not isinstance(payload, dict) or payload.get("success") is not True:
            raise ValueError(_text(payload.get("message")) or "lookup failed")
        connection = payload.get("connection") or {}
        timezone = payload.get("timezone") or {}
        return {
            "status": "ok",
            "country_code": _text(payload.get("country_code"), 8),
            "country": _text(payload.get("country")),
            "region": _text(payload.get("region")),
            "city": _text(payload.get("city")),
            "latitude": payload.get("latitude"),
            "longitude": payload.get("longitude"),
            "timezone": _text(timezone.get("id")),
            "asn": connection.get("asn"),
            "organization": _text(
                connection.get("org") or connection.get("isp"), 200
            ),
            "checked_at": checked_at,
        }
    except (HTTPError, URLError, TimeoutError, ValueError, json.JSONDecodeError) as exc:
        return {
            "status": "error",
            "checked_at": checked_at,
            "error": _text(exc, 240) or "lookup failed",
        }


def store_from_environment() -> AccountStore:
    database = os.environ.get("UZENET_DB_PATH", "/var/lib/uzenet/accounts.db")
    pepper = os.environ.get("UZENET_DEVICE_PEPPER", "")
    if len(pepper) < 32:
        raise SystemExit("UZENET_DEVICE_PEPPER is missing or too short")
    store = AccountStore(database, pepper)
    store.initialize()
    return store


def enrich_pending(
    store: AccountStore,
    limit: int = 25,
    endpoint: str = DEFAULT_ENDPOINT,
    lookup=lookup_ip,
) -> tuple[int, int]:
    completed = 0
    failed = 0
    store.backfill_cached_geoip()
    for remote_ip in store.pending_geoip_addresses(limit):
        result = lookup(remote_ip, endpoint)
        store.cache_geoip(remote_ip, result)
        if result["status"] == "error":
            failed += 1
        else:
            completed += 1
    return completed, failed


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Enrich pending UzeNet audit IPs with cached GeoIP data"
    )
    parser.add_argument("--limit", type=int, default=25)
    parser.add_argument(
        "--endpoint",
        default=os.environ.get("UZENET_GEOIP_ENDPOINT", DEFAULT_ENDPOINT),
    )
    args = parser.parse_args()
    if "{ip}" not in args.endpoint:
        raise SystemExit("GeoIP endpoint must contain {ip}")
    store = store_from_environment()
    completed, failed = enrich_pending(
        store, max(1, min(args.limit, 25)), args.endpoint
    )
    print(f"GeoIP enrichment: {completed} completed, {failed} deferred")


if __name__ == "__main__":
    main()
