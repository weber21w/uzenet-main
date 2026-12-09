#!/usr/bin/env python3
"""Configure Room's advertised UDP IPv4 without guessing from a private NIC."""
import argparse
import ipaddress
import os
from pathlib import Path
import subprocess
import tempfile
from urllib.request import urlopen

KEY = "UZENET_UN_RELAY_IPV4"
SERVICES = ("https://api4.ipify.org", "https://checkip.amazonaws.com")


def ipv4(value, public=False):
    address = ipaddress.IPv4Address(value.strip())
    if address.is_unspecified or address.is_multicast or address.is_loopback:
        raise ValueError("Not a usable Room IPv4 address")
    if public and not address.is_global:
        raise ValueError("Detected address is not public")
    return str(address)


def fetch(url):
    with urlopen(url, timeout=5) as response:
        return response.read(128).decode("ascii").strip()


def resolve(domain):
    result = subprocess.run(["getent", "ahostsv4", domain], check=True,
                            capture_output=True, text=True, timeout=5)
    return {line.split()[0] for line in result.stdout.splitlines() if line.strip()}


def choose(existing, override, domain, lookup=fetch, dns=resolve):
    if override != "auto":
        return ipv4(override), "explicit override"
    entries = [line.split("=", 1)[1].strip().strip('\"\'') for line in existing.splitlines()
               if line.strip().startswith(KEY + "=")]
    if entries:
        if len(entries) != 1:
            raise ValueError("Duplicate Room IPv4 settings; correct room-network.env")
        return ipv4(entries[0]), "existing configuration"
    # Independent HTTPS observations must agree, and the game hostname must
    # resolve there. This catches VPN/proxy egress and stale/proxied DNS.
    addresses = {ipv4(lookup(url), public=True) for url in SERVICES}
    if len(addresses) != 1:
        raise ValueError("Public IPv4 services disagree")
    address = addresses.pop()
    if address not in dns(domain):
        raise ValueError("Detected public IPv4 does not match the hostname's A records")
    return address, "HTTPS discovery confirmed by DNS"


def configure(path, domain, override="auto", dry_run=False):
    if path.is_symlink():
        raise ValueError("Refusing a symlink configuration file")
    existing = path.read_text() if path.exists() else ""
    address, source = choose(existing, override, domain)
    if not dry_run and source != "existing configuration":
        lines = [line for line in existing.splitlines() if not line.strip().startswith(KEY + "=")]
        lines.append(f"{KEY}={address}")
        path.parent.mkdir(parents=True, exist_ok=True)
        fd, temporary = tempfile.mkstemp(prefix=".room-network-", dir=path.parent)
        try:
            with os.fdopen(fd, "w") as stream:
                stream.write("\n".join(lines) + "\n")
            os.replace(temporary, path)
        finally:
            if os.path.exists(temporary): os.unlink(temporary)
    print(f"Room public UDP IPv4: {address} ({source})")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--domain", required=True)
    parser.add_argument("--ipv4", default="auto")
    parser.add_argument("--config", type=Path, default=Path("/etc/uzenet/room-network.env"))
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()
    try:
        configure(args.config, args.domain, args.ipv4, args.dry_run)
    except (OSError, ValueError, UnicodeError, subprocess.SubprocessError) as exc:
        parser.exit(1, f"Room IPv4 configuration failed: {exc}. Correct DNS/connectivity or supply --relay-ipv4 ADDRESS to the installer.\n")


if __name__ == "__main__": main()
