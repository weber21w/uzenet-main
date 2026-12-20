#!/usr/bin/env python3
from __future__ import annotations

from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import sqlite3
import sys
import tempfile
import time

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))

from account_store import AccountStore, AuthenticationError, ConflictError, ValidationError
import signup_terms
from enroll_protocol import pack_success, unpack_response

PEPPER="adversarial-enrollment-pepper-with-at-least-32-characters"

class FakeFactory:
    def __init__(self, root: Path): self.root=root
    def __call__(self, display_name: str, recovery_code: str):
        name=f"candidate-{os.urandom(12).hex()}.bin"
        (self.root/name).write_bytes((display_name+"|"+recovery_code).encode())
        return name, os.urandom(32)
    def cleanup(self,name: str): (self.root/name).unlink(missing_ok=True)

def expect(exc, fn):
    try: fn()
    except exc: return
    raise AssertionError(f"expected {exc.__name__}")

def main():
    with tempfile.TemporaryDirectory(prefix="uzenet-enroll-adversarial-") as td:
        root=Path(td); bundles=root/"bundles"; bundles.mkdir()
        store=AccountStore(str(root/"accounts.db"),PEPPER,scrypt_n=1024); store.initialize(); factory=FakeFactory(bundles)

        # Normalization/replay surface.
        for bad in ("", "UZEN-AAAA", "AAAA-BBBB-CCCC-DDDD", "UZEN-!!!!-BBBB-CCCC-DDDD"):
            expect(AuthenticationError, lambda bad=bad: store.redeem_invite(bad,factory))

        invite,code=store.create_invite("RaceUser",expires_seconds=3600)
        # Account invitations need the service agreement before redemption.
        expect(ValidationError, lambda: store.redeem_invite(code,factory))
        signup_terms.accept_enrollment(store,code,"203.0.113.8",signup_terms.VERSION)
        # Eight concurrent redemptions must collapse onto one pending identity and bundle.
        with ThreadPoolExecutor(max_workers=8) as pool:
            rows=list(pool.map(lambda _n: store.redeem_invite(code,factory,"203.0.113.8"),range(8)))
        names={row["bundle_file_name"] for row in rows}; assert len(names)==1
        with store.connect() as db:
            row=db.execute("SELECT user_id,device_code_id,state FROM account_invites WHERE id=?",(invite["id"],)).fetchone()
            assert row["state"]=="enrolling"
            assert db.execute("SELECT COUNT(*) FROM users WHERE display_name='RaceUser'").fetchone()[0]==1
            assert db.execute("SELECT COUNT(*) FROM device_codes WHERE user_id=?",(row["user_id"],)).fetchone()[0]==1
        assert len(list(bundles.iterdir()))==1, "losing race candidates were not cleaned"

        # Revoking a started account enrollment suspends only its pending account.
        assert store.revoke_invite(invite["id"],actor_user_id=None)
        with store.connect() as db:
            assert db.execute("SELECT status FROM users WHERE id=?",(row["user_id"],)).fetchone()[0]=="suspended"
        expect(AuthenticationError, lambda: store.redeem_invite(code,factory))

        # Expiry before redemption does not mint anything.
        exp,exp_code=store.create_invite("ExpireMe",expires_seconds=300)
        with store.connect() as db: db.execute("UPDATE account_invites SET expires_at=? WHERE id=?",(int(time.time())-1,exp["id"]))
        expect(ValidationError, lambda: store.redeem_invite(exp_code,factory))
        with store.connect() as db:
            assert db.execute("SELECT COUNT(*) FROM users WHERE display_name='ExpireMe'").fetchone()[0]==0

        # Device invitations must never suspend or alter the active account on expiry/revoke.
        uid,_=store.register("ActiveUser","active-user-password-123",None)
        recovery=store.rotate_recovery_code(uid,None)
        with store.connect() as db: old_hash=db.execute("SELECT code_hash FROM account_recovery_codes WHERE user_id=?",(uid,)).fetchone()[0]
        dev,dev_code=store.create_device_invite(uid,expires_seconds=3600)
        devrow=store.redeem_invite(dev_code,factory)
        assert devrow["user_id"]==uid
        assert store.revoke_invite(dev["id"])
        with store.connect() as db:
            assert db.execute("SELECT status FROM users WHERE id=?",(uid,)).fetchone()[0]=="active"
            assert db.execute("SELECT code_hash FROM account_recovery_codes WHERE user_id=?",(uid,)).fetchone()[0]==old_hash
            assert db.execute("SELECT revoked_at FROM device_codes WHERE id=?",(devrow["device_code_id"],)).fetchone()[0] is not None
        dev2,dev_code2=store.create_device_invite(uid,expires_seconds=3600)
        devrow2=store.redeem_invite(dev_code2,factory)
        with store.connect() as db: db.execute("UPDATE account_invites SET expires_at=? WHERE id=?",(int(time.time())-1,dev2["id"]))
        store.expire_invites()
        with store.connect() as db:
            assert db.execute("SELECT status FROM users WHERE id=?",(uid,)).fetchone()[0]=="active"
            assert db.execute("SELECT code_hash FROM account_recovery_codes WHERE user_id=?",(uid,)).fetchone()[0]==old_hash
            assert db.execute("SELECT revoked_at FROM device_codes WHERE id=?",(devrow2["device_code_id"],)).fetchone()[0] is not None

        # Transactional replacement failure paths never revoke the old established device.
        with store.connect() as db:
            now=int(time.time())
            cur=db.execute("INSERT INTO device_codes(user_id,label,code_hash,code_last4,created_at) VALUES(?,?,?,?,?)",
                           (uid,"Old Console",store.device_digest("24681357"),"1357",now))
            old_device=int(cur.lastrowid)
            db.execute("INSERT INTO device_certificates(device_code_id,pubkey_sha256,created_at) VALUES(?,?,?)",
                       (old_device,b"O"*32,now))
        rep,rep_code=store.create_replacement_invite(uid,old_device,expires_seconds=3600)
        rep_row=store.redeem_invite(rep_code,factory)
        assert store.revoke_invite(rep["id"])
        with store.connect() as db:
            assert db.execute("SELECT revoked_at FROM device_codes WHERE id=?",(old_device,)).fetchone()[0] is None
            assert db.execute("SELECT revoked_at FROM device_codes WHERE id=?",(rep_row["device_code_id"],)).fetchone()[0] is not None
        rep2,rep_code2=store.create_replacement_invite(uid,old_device,expires_seconds=3600)
        rep_row2=store.redeem_invite(rep_code2,factory)
        with store.connect() as db:
            db.execute("UPDATE account_invites SET expires_at=? WHERE id=?",(int(time.time())-1,rep2["id"]))
        store.expire_invites()
        with store.connect() as db:
            assert db.execute("SELECT revoked_at FROM device_codes WHERE id=?",(old_device,)).fetchone()[0] is None
            assert db.execute("SELECT revoked_at FROM device_codes WHERE id=?",(rep_row2["device_code_id"],)).fetchone()[0] is not None

        # User-side device revocation must terminate any related live invite.
        revoke_uid,_=store.register("RevokeUser","revoke-user-password-123",None)
        candidate_inv,candidate_code=store.create_device_invite(revoke_uid,expires_seconds=3600)
        candidate_row=store.redeem_invite(candidate_code,factory)
        assert store.revoke_device_code(revoke_uid,candidate_row["device_code_id"],"203.0.113.55")
        with store.connect() as db:
            assert db.execute("SELECT state FROM account_invites WHERE id=?",(candidate_inv["id"],)).fetchone()[0]=="revoked"
            assert db.execute("SELECT revoked_at FROM device_codes WHERE id=?",(candidate_row["device_code_id"],)).fetchone()[0] is not None
            assert db.execute("SELECT status FROM users WHERE id=?",(revoke_uid,)).fetchone()[0]=="active"

        # Revoking the old side of an ENROLLING replacement aborts and revokes
        # its candidate too; there must be no resumable credential left behind.
        with store.connect() as db:
            now=int(time.time())
            cur=db.execute("INSERT INTO device_codes(user_id,label,code_hash,code_last4,created_at) VALUES(?,?,?,?,?)",
                           (revoke_uid,"Replace Target",store.device_digest("97531864"),"1864",now))
            replace_target=int(cur.lastrowid)
            db.execute("INSERT INTO device_certificates(device_code_id,pubkey_sha256,created_at) VALUES(?,?,?)",
                       (replace_target,b"T"*32,now))
        abort_inv,abort_code=store.create_replacement_invite(revoke_uid,replace_target,expires_seconds=3600)
        abort_row=store.redeem_invite(abort_code,factory)
        visible={item["id"]:item for item in store.list_device_codes(revoke_uid)}
        assert visible[replace_target]["replacement_pending"] is True
        assert visible[abort_row["device_code_id"]]["invite_state"]=="enrolling"
        assert visible[abort_row["device_code_id"]]["replaces_device_code_id"]==replace_target
        assert store.revoke_device_code(revoke_uid,replace_target,"203.0.113.56")
        with store.connect() as db:
            assert db.execute("SELECT state FROM account_invites WHERE id=?",(abort_inv["id"],)).fetchone()[0]=="revoked"
            assert db.execute("SELECT revoked_at FROM device_codes WHERE id=?",(replace_target,)).fetchone()[0] is not None
            assert db.execute("SELECT revoked_at FROM device_codes WHERE id=?",(abort_row["device_code_id"],)).fetchone()[0] is not None

        # Revoke-all also cancels unredeemed and ENROLLING device invitations.
        with store.connect() as db:
            now=int(time.time())
            cur=db.execute("INSERT INTO device_codes(user_id,label,code_hash,code_last4,created_at) VALUES(?,?,?,?,?)",
                           (revoke_uid,"All Target",store.device_digest("86429753"),"9753",now))
            all_target=int(cur.lastrowid)
            db.execute("INSERT INTO device_certificates(device_code_id,pubkey_sha256,created_at) VALUES(?,?,?)",
                       (all_target,b"A"*32,now))
        all_rep,all_rep_code=store.create_replacement_invite(revoke_uid,all_target,expires_seconds=3600)
        all_rep_row=store.redeem_invite(all_rep_code,factory)
        revoked_rows=store.revoke_all_device_codes(revoke_uid,"203.0.113.57")
        assert revoked_rows
        with store.connect() as db:
            assert db.execute("SELECT state FROM account_invites WHERE id=?",(all_rep["id"],)).fetchone()[0]=="revoked"
            assert db.execute("SELECT revoked_at FROM device_codes WHERE id=?",(all_target,)).fetchone()[0] is not None
            assert db.execute("SELECT revoked_at FROM device_codes WHERE id=?",(all_rep_row["device_code_id"],)).fetchone()[0] is not None

        # The no-device branch still cancels an unredeemed DEVICE invitation.
        empty_uid,_=store.register("EmptyRevoke","empty-revoke-password-123",None)
        unredeemed,_=store.create_device_invite(empty_uid,expires_seconds=3600)
        assert store.revoke_all_device_codes(empty_uid,"203.0.113.58")==[]
        with store.connect() as db:
            assert db.execute("SELECT state FROM account_invites WHERE id=?",(unredeemed["id"],)).fetchone()[0]=="revoked"

        # Protocol decoder must reject every truncation and length corruption cleanly.
        valid=pack_success("ActiveUser", "", b"C"*80)
        assert unpack_response(valid)["recovery_code"]==""
        for cut in range(len(valid)):
            expect(ValueError, lambda cut=cut: unpack_response(valid[:cut]))
        for pos in (4,6,7,8,9):
            damaged=bytearray(valid); damaged[pos]^=0x7f
            expect(ValueError, lambda damaged=bytes(damaged): unpack_response(damaged))

        # Terminal bundles are discoverable for short-lived key cleanup.
        terminal=store.terminal_invite_bundles(); assert terminal
        for invite_id,name in terminal:
            factory.cleanup(name); store.clear_invite_bundle(invite_id,name)
        assert not list(bundles.iterdir())

    print("PASS: enrollment race/replay/expiry/revoke/truncation adversarial matrix")

if __name__=="__main__": main()
