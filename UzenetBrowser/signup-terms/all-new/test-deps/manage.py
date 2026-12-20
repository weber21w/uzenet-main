#!/usr/bin/env python3
from __future__ import annotations

import argparse
from datetime import datetime, timezone
import getpass
import json
import os
from pathlib import Path
import sys
import time
from urllib import request
from urllib.error import HTTPError, URLError

from account_store import AccountStore, DEFAULT_PERMISSIONS, KNOWN_PERMISSIONS


def store_from_environment() -> AccountStore:
    database = os.environ.get("UZENET_DB_PATH", "/var/lib/uzenet/accounts.db")
    pepper = os.environ.get("UZENET_DEVICE_PEPPER", "")
    if len(pepper) < 32:
        raise SystemExit("UZENET_DEVICE_PEPPER is missing or too short")
    store = AccountStore(database, pepper)
    store.initialize()
    return store


def user_id(db, display_name: str) -> int:
    row = db.execute(
        "SELECT id FROM users WHERE display_name=?", (display_name,)
    ).fetchone()
    if not row:
        raise SystemExit(f"account not found: {display_name}")
    return int(row["id"])


def add_history_arguments(parser: argparse.ArgumentParser) -> None:
    parser.add_argument("--limit", type=int, default=100)
    parser.add_argument("--display-name")
    parser.add_argument("--json", action="store_true")


def print_history(db, args, logins_only: bool) -> None:
    limit = max(1, min(int(args.limit), 1000))
    conditions = []
    values: list[object] = []
    if logins_only:
        conditions.append(
            "a.event IN ('account.login_succeeded','account.login_failed',"
            "'room.login_succeeded','room.login_failed')"
        )
    if args.display_name:
        conditions.append(
            "(u.display_name=? COLLATE NOCASE OR "
            "(a.event='account.login_failed' AND a.detail=? COLLATE NOCASE))"
        )
        values.extend((args.display_name, args.display_name))
    where = " WHERE " + " AND ".join(conditions) if conditions else ""
    values.append(limit)
    rows = [
        dict(row)
        for row in db.execute(
            "SELECT a.id,a.created_at,a.event,u.display_name,a.detail,a.remote_ip,"
            "a.geo_status,a.country_code,a.country,a.region,a.city,a.latitude,"
            "a.longitude,a.timezone,a.asn,a.organization "
            "FROM audit_log a LEFT JOIN users u ON u.id=a.user_id"
            + where
            + " ORDER BY a.id DESC LIMIT ?",
            values,
        )
    ]
    if args.json:
        print(json.dumps(rows, indent=2, sort_keys=True))
        return

    print("UTC TIME             RESULT/EVENT               DISPLAY        IP")
    print("                    LOCATION / NETWORK")
    for row in rows:
        timestamp = datetime.fromtimestamp(
            int(row["created_at"]), tz=timezone.utc
        ).strftime("%Y-%m-%d %H:%M:%S")
        display = row["display_name"]
        if not display and row["event"] == "account.login_failed":
            display = row["detail"]
        location = ", ".join(
            value
            for value in (row["city"], row["region"], row["country"])
            if value
        )
        if not location:
            location = (
                "private/LAN"
                if row["geo_status"] == "private"
                else "GeoIP pending"
            )
        network = ""
        if row["asn"]:
            network = f"AS{row['asn']}"
        if row["organization"]:
            network = f"{network} {row['organization']}".strip()
        print(
            f"{timestamp}  {row['event']:<26} "
            f"{str(display or '-')[:13]:<13}  {row['remote_ip'] or '-'}"
        )
        print(f"                    {location}{' — ' + network if network else ''}")


def validate_lichess_token(token: str) -> tuple[str, str, list[str]]:
    if not token or len(token) > 4096 or not token.replace("_", "").isalnum():
        raise SystemExit("invalid Lichess token format")
    base = os.environ.get("UZENET_LICHESS_BASE_URL", "https://lichess.org").rstrip("/")
    try:
        token_request = request.Request(
            f"{base}/api/token/test",
            data=token.encode("ascii"),
            headers={"Accept": "application/json", "Content-Type": "text/plain"},
            method="POST",
        )
        with request.urlopen(token_request, timeout=12) as response:
            token_result = json.load(response)
        token_info = token_result.get(token)
        if not isinstance(token_info, dict):
            raise SystemExit("Lichess rejected the token")
        scopes = [
            scope.strip()
            for scope in str(token_info.get("scopes", "")).split(",")
            if scope.strip()
        ]
        if "board:play" not in scopes:
            raise SystemExit("the Lichess token must include board:play")
        account_request = request.Request(
            f"{base}/api/account",
            headers={
                "Accept": "application/json",
                "Authorization": f"Bearer {token}",
            },
        )
        with request.urlopen(account_request, timeout=12) as response:
            account = json.load(response)
    except (HTTPError, URLError, TimeoutError, ValueError) as exc:
        raise SystemExit(f"could not validate the Lichess token: {exc}") from exc
    if not account.get("id"):
        raise SystemExit("Lichess did not return an account for the token")
    return (
        str(account["id"]),
        str(account.get("username") or account["id"]),
        scopes,
    )


def main() -> None:
    parser = argparse.ArgumentParser(description="Administer UzeNet accounts")
    subparsers = parser.add_subparsers(dest="command", required=True)
    subparsers.add_parser("init", help="initialize or upgrade the account database")
    subparsers.add_parser("list", help="list accounts")
    invite_parser = subparsers.add_parser(
        "invite", help="create a one-use ESPSETUP enrollment invitation"
    )
    invite_parser.add_argument("display_name")
    invite_parser.add_argument("--days", type=int, default=7)
    invite_parser.add_argument("--note", default="")
    device_invite_parser = subparsers.add_parser(
        "invite-device", help="create a one-use invitation for another device"
    )
    device_invite_parser.add_argument("display_name")
    device_invite_parser.add_argument("--days", type=int, default=7)
    device_invite_parser.add_argument("--note", default="")
    replace_invite_parser = subparsers.add_parser(
        "invite-replace", help="transactionally replace or renew one certificate device"
    )
    replace_invite_parser.add_argument("display_name")
    replace_invite_parser.add_argument("device_id", type=int)
    replace_invite_parser.add_argument("--days", type=int, default=7)
    replace_invite_parser.add_argument("--note", default="")
    recover_invite_parser = subparsers.add_parser(
        "invite-recover", help="replace a lost/corrupt ESP certificate or module"
    )
    recover_invite_parser.add_argument("display_name")
    recover_invite_parser.add_argument("device_id", type=int)
    recover_invite_parser.add_argument("--days", type=int, default=7)
    recover_invite_parser.add_argument("--note", default="")
    expiring_parser = subparsers.add_parser(
        "cert-expiring", help="list active certificate devices due for renewal"
    )
    expiring_parser.add_argument("--days", type=int, default=180)
    invites_parser = subparsers.add_parser(
        "invites", help="list pending console enrollment invitations"
    )
    invites_parser.add_argument("--all", action="store_true")
    revoke_invite_parser = subparsers.add_parser(
        "invite-revoke", help="revoke a pending enrollment invitation by ID"
    )
    revoke_invite_parser.add_argument("invite_id", type=int)
    audit_parser = subparsers.add_parser(
        "audit", help="show the permanent account security audit history"
    )
    add_history_arguments(audit_parser)
    login_parser = subparsers.add_parser(
        "logins", help="show successful and failed login history"
    )
    add_history_arguments(login_parser)
    lichess_default = subparsers.add_parser(
        "lichess-default", help="manage the shared fallback Lichess account"
    )
    lichess_default.add_argument("action", choices=("set", "status", "remove"))
    lichess_default.add_argument(
        "--token-file",
        help="read the token from this file instead of a hidden prompt",
    )
    for action in ("grant", "revoke"):
        command = subparsers.add_parser(action, help=f"{action} a permission")
        command.add_argument("display_name")
        command.add_argument("permission", choices=sorted(KNOWN_PERMISSIONS))
    for action in ("activate", "suspend"):
        command = subparsers.add_parser(action, help=f"{action} an account")
        command.add_argument("display_name")
    founder_command = subparsers.add_parser(
        "make-founder", help="permanently designate an account as a founder"
    )
    founder_command.add_argument("display_name")
    args = parser.parse_args()
    store = store_from_environment()

    if args.command == "init":
        print(f"initialized {store.database_path}")
        return

    if args.command == "invite":
        invite, code = store.create_invite(
            args.display_name, expires_seconds=int(args.days) * 86400, note=args.note
        )
        expires = datetime.fromtimestamp(
            int(invite["expires_at"]), tz=timezone.utc
        ).strftime("%Y-%m-%d %H:%M UTC")
        print("UzeNet ESPSETUP invitation created")
        print(f"User:    {invite['display_name']}")
        print(f"Code:    {code}")
        print(f"Expires: {expires}")
        print("The code is shown once; send it privately to the user.")
        return

    if args.command in {"invite-device", "invite-replace", "invite-recover"}:
        with store.connect() as db:
            target_user_id = user_id(db, args.display_name)
        if args.command == "invite-device":
            invite, code = store.create_device_invite(
                target_user_id, expires_seconds=int(args.days) * 86400, note=args.note
            )
            kind = "additional-device"
        else:
            note = args.note
            if args.command == "invite-recover" and not note:
                note = f"Recover/replace device #{int(args.device_id)}"
            invite, code = store.create_replacement_invite(
                target_user_id, int(args.device_id),
                expires_seconds=int(args.days) * 86400, note=note
            )
            kind = "recovery/replacement" if args.command == "invite-recover" else "replacement/renewal"
        expires = datetime.fromtimestamp(
            int(invite["expires_at"]), tz=timezone.utc
        ).strftime("%Y-%m-%d %H:%M UTC")
        print(f"UzeNet ESPSETUP {kind} invitation created")
        print(f"User:    {invite['display_name']}")
        if invite.get("replaces_device_code_id"):
            print(f"Replaces device: {invite['replaces_device_code_id']} ({invite.get('replaces_device_label','')})")
        print(f"Code:    {code}")
        print(f"Expires: {expires}")
        print("The code is shown once; send it privately to the user.")
        return

    if args.command == "cert-expiring":
        rows = store.list_expiring_certificates(int(args.days))
        print("USER          DEVICE  EXPIRES UTC         DAYS  LABEL")
        for row in rows:
            expires = datetime.fromtimestamp(
                int(row["not_after_at"]), tz=timezone.utc
            ).strftime("%Y-%m-%d %H:%M")
            print(
                f"{str(row['display_name'])[:13]:<13} {int(row['device_id']):6d}  {expires}  "
                f"{int(row['days_remaining']):5d}  {str(row['label'])[:32]}"
            )
        if not rows:
            print(f"No active device certificates expire within {int(args.days)} days.")
        return

    if args.command == "invites":
        rows = store.list_invites(include_terminal=bool(args.all))
        print("ID     KIND     STATE       EXPIRES UTC         DISPLAY        NOTE")
        for row in rows:
            expires = datetime.fromtimestamp(
                int(row["expires_at"]), tz=timezone.utc
            ).strftime("%Y-%m-%d %H:%M")
            kind = ("REPLACE" if row.get("replaces_device_code_id") else
                    "DEVICE" if row.get("purpose") == "device" else "ACCOUNT")
            print(
                f"{int(row['id']):5d}  {kind:<8} {str(row['state']):<11} {expires}  "
                f"{str(row['display_name'])[:13]:<13}  {str(row['note'] or '')[:40]}"
            )
        return

    if args.command == "invite-revoke":
        if not store.revoke_invite(args.invite_id):
            raise SystemExit("invite not found or already terminal")
        print(f"revoked invite {args.invite_id}")
        return

    if args.command == "lichess-default":
        if args.action == "status":
            account = store.get_default_lichess_account()
            if account:
                print(f"configured: {account['lichess_username']} (casual, one game at a time)")
            else:
                print("not configured")
            return
        if args.action == "remove":
            removed = store.delete_default_lichess_account()
            print("removed" if removed else "not configured")
            return
        secret = os.environ.get("UZENET_SESSION_SECRET", "")
        if len(secret) < 32:
            raise SystemExit("UZENET_SESSION_SECRET is missing or too short")
        if args.token_file:
            try:
                token = Path(args.token_file).read_text(encoding="utf-8").strip()
            except OSError as exc:
                raise SystemExit(f"could not read token file: {exc}") from exc
        else:
            token = getpass.getpass("Lichess board:play token: ").strip()
        lichess_id, username, scopes = validate_lichess_token(token)
        store.set_default_lichess_account(
            lichess_id, username, token, scopes, secret
        )
        print(f"configured: {username} (casual, one game at a time)")
        return

    with store.connect() as db:
        if args.command == "list":
            rows = db.execute(
                "SELECT u.id,u.display_name,u.status,"
                "CASE WHEN f.user_id IS NOT NULL THEN 'founder' "
                "WHEN EXISTS(SELECT 1 FROM user_permissions p "
                "WHERE p.user_id=u.id AND p.permission='admin.access') THEN 'admin' "
                "ELSE 'user' END AS role "
                "FROM users u LEFT JOIN account_founders f ON f.user_id=u.id "
                "ORDER BY u.id"
            )
            print("ID     STATUS      ROLE      DISPLAY")
            for row in rows:
                print(
                    f"{row['id']:5d}  {row['status']:<11} {row['role']:<9} {row['display_name']}"
                )
            return

        if args.command in {"audit", "logins"}:
            print_history(db, args, args.command == "logins")
            return

        uid = user_id(db, args.display_name)
        now = int(time.time())
        founder = bool(
            db.execute("SELECT 1 FROM account_founders WHERE user_id=?", (uid,)).fetchone()
        )
        if founder and args.command != "make-founder":
            raise SystemExit("founder accounts cannot be modified")
        if args.command == "make-founder":
            store.make_founder(uid)
        elif args.command == "grant":
            db.execute(
                "INSERT OR IGNORE INTO user_permissions(user_id,permission,granted_at)"
                " VALUES(?,?,?)",
                (uid, args.permission, now),
            )
        elif args.command == "revoke":
            db.execute(
                "DELETE FROM user_permissions WHERE user_id=? AND permission=?",
                (uid, args.permission),
            )
        elif args.command == "activate":
            db.execute(
                "UPDATE users SET status='active',updated_at=? WHERE id=?", (now, uid)
            )
            db.executemany(
                "INSERT OR IGNORE INTO user_permissions"
                "(user_id,permission,granted_at) VALUES(?,?,?)",
                ((uid, permission, now) for permission in DEFAULT_PERMISSIONS),
            )
        elif args.command == "suspend":
            db.execute(
                "UPDATE users SET status='suspended',updated_at=? WHERE id=?", (now, uid)
            )
        print(f"{args.command}: {args.display_name}")


if __name__ == "__main__":
    main()
