#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <syslog.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <sqlite3.h>

#include "uzenet-permissions.h"

#ifndef SOCK_PATH
#define SOCK_PATH "/run/uzenet/identity.sock"
#endif
#ifndef DB_PATH
#define DB_PATH "/var/lib/uzenet/accounts.db"
#endif
#ifndef IDENTITY_TCP_PORT
#define IDENTITY_TCP_PORT 0
#endif

#define PASS_LEN 8
/* Identity serves one request at a time; never let a slow or silent peer hold it. */
#define CLIENT_IO_TIMEOUT_SEC 2
#define AUDIT_MAGIC "UZLOG001"
#define CERT_QUERY_MAGIC "UZCERT01"
#define CERT_BIND_MAGIC "UZBIND01"
#define NAME_QUERY_MAGIC "UZNAME01"
#define NAME_WIDTH_QUERY_MAGIC "UZNAME02"
#define DISPLAY_NAME_MAX 13
#define PUBKEY_SHA256_LEN 32

static int write_full(int fd, const uint8_t *buf, size_t len){
	size_t sent = 0;
	while(sent < len){
		ssize_t n = write(fd, buf + sent, len - sent);
		if(n > 0){
			sent += (size_t)n;
			continue;
		}
		if(n < 0 && errno == EINTR)
			continue;
		return 0;
	}
	return 1;
}

static int read_full(int fd, uint8_t *buf, size_t len){
	size_t got = 0;
	while(got < len){
		ssize_t n = read(fd, buf + got, len - got);
		if(n > 0){
			got += (size_t)n;
			continue;
		}
		if(n < 0 && errno == EINTR)
			continue;
		return 0;
	}
	return 1;
}

static int code_hmac_hex(const char *pepper, const uint8_t code[PASS_LEN], char out[65]){
	unsigned char digest[EVP_MAX_MD_SIZE];
	unsigned int digest_len = 0;
	static const char hex[] = "0123456789abcdef";

	if(!pepper || !pepper[0])
		return 0;
	if(!HMAC(EVP_sha256(), pepper, (int)strlen(pepper), code, PASS_LEN,
	         digest, &digest_len) || digest_len != 32)
		return 0;

	for(unsigned i = 0; i < digest_len; ++i){
		out[i * 2] = hex[digest[i] >> 4];
		out[i * 2 + 1] = hex[digest[i] & 15];
	}
	out[64] = 0;
	return 1;
}

static uint32_t permission_bit(const char *name){
	if(!strcmp(name, "browser.guest")) return UZ_ID_BROWSER_GUEST;
	if(!strcmp(name, "browser.guest.isolated")) return UZ_ID_GUEST_ISOLATED;
	if(!strcmp(name, "radio.use")) return UZ_PERM_RADIO_USE;
	if(!strcmp(name, "chat.use")) return UZ_PERM_CHAT_USE;
	if(!strcmp(name, "matchmaking.use")) return UZ_PERM_MATCHMAKING_USE;
	if(!strcmp(name, "roms.download")) return UZ_PERM_ROMS_DOWNLOAD;
	if(!strcmp(name, "scores.submit")) return UZ_PERM_SCORES_SUBMIT;
	if(!strcmp(name, "room.use")) return UZ_PERM_ROOM_USE;
	if(!strcmp(name, "gameplay.use")) return UZ_PERM_GAMEPLAY_USE;
	if(!strcmp(name, "sideload.use")) return UZ_PERM_SIDELOAD_USE;
	if(!strcmp(name, "updater.use")) return UZ_PERM_UPDATER_USE;
	if(!strcmp(name, "phone.use")) return UZ_PERM_PHONE_USE;
	if(!strcmp(name, "external.proxy")) return UZ_PERM_EXTERNAL_PROXY;
	if(!strcmp(name, "ssh.use")) return UZ_PERM_SSH_USE;
	if(!strcmp(name, "lichess.use")) return UZ_PERM_LICHESS_USE;
	if(!strcmp(name, "browser.use")) return UZ_PERM_BROWSER_USE;
	if(!strcmp(name, "developer.upload")) return UZ_PERM_DEVELOPER_UPLOAD;
	if(!strcmp(name, "admin.access")) return UZ_PERM_ADMIN_ACCESS;
	return 0;
}

static int load_permissions(sqlite3 *db, int raw_uid, uint32_t *permissions){
	sqlite3_stmt *stmt = NULL;
	const char *founder_sql =
		"SELECT 1 FROM account_founders WHERE user_id=?1";
	const char *permission_sql =
		"SELECT permission FROM user_permissions WHERE user_id=?1";

	if(sqlite3_prepare_v2(db, founder_sql, -1, &stmt, NULL) != SQLITE_OK)
		return 0;
	sqlite3_bind_int(stmt, 1, raw_uid);
	if(sqlite3_step(stmt) == SQLITE_ROW){
		sqlite3_finalize(stmt);
		*permissions = UZ_PERM_ALL;
		return 1;
	}
	sqlite3_finalize(stmt);
	stmt = NULL;

	if(sqlite3_prepare_v2(db, permission_sql, -1, &stmt, NULL) != SQLITE_OK)
		return 0;
	sqlite3_bind_int(stmt, 1, raw_uid);
	*permissions = 0;
	while(sqlite3_step(stmt) == SQLITE_ROW){
		const unsigned char *name = sqlite3_column_text(stmt, 0);
		if(name)
			*permissions |= permission_bit((const char*)name);
	}
	sqlite3_finalize(stmt);
	return 1;
}

static int ensure_user_alias_columns(sqlite3 *db){
	static const struct { const char *name; const char *decl; } cols[] = {
		{"display_name_10", "TEXT NOT NULL DEFAULT '' COLLATE NOCASE"},
		{"display_name_7", "TEXT NOT NULL DEFAULT '' COLLATE NOCASE"},
		{"display_name_4", "TEXT NOT NULL DEFAULT '' COLLATE NOCASE"},
		{"fujinet_name", "TEXT NOT NULL DEFAULT '' COLLATE NOCASE"},
	};
	for(size_t ci = 0; ci < sizeof(cols)/sizeof(cols[0]); ++ci){
		int found = 0;
		sqlite3_stmt *stmt = NULL;
		if(sqlite3_prepare_v2(db, "PRAGMA table_info(users)", -1, &stmt, NULL) != SQLITE_OK)
			return 0;
		while(sqlite3_step(stmt) == SQLITE_ROW){
			const unsigned char *name = sqlite3_column_text(stmt, 1);
			if(name && !strcmp((const char*)name, cols[ci].name)){ found = 1; break; }
		}
		sqlite3_finalize(stmt);
		if(!found){
			char sql[192];
			snprintf(sql, sizeof(sql), "ALTER TABLE users ADD COLUMN %s %s", cols[ci].name, cols[ci].decl);
			if(sqlite3_exec(db, sql, NULL, NULL, NULL) != SQLITE_OK) return 0;
		}
	}
	return sqlite3_exec(db,
		"UPDATE users SET "
		"display_name_10=CASE WHEN display_name_10='' THEN substr(display_name,1,10) ELSE display_name_10 END,"
		"display_name_7=CASE WHEN display_name_7='' THEN substr(display_name,1,7) ELSE display_name_7 END,"
		"display_name_4=CASE WHEN display_name_4='' THEN substr(display_name,1,4) ELSE display_name_4 END",
		NULL, NULL, NULL) == SQLITE_OK;
}

static int ensure_certificate_schema(const char *db_path){
	sqlite3 *db = NULL;
	char *error = NULL;
	const char *sql =
		"PRAGMA foreign_keys=ON;"
		"CREATE TABLE IF NOT EXISTS account_founders ("
		"user_id INTEGER PRIMARY KEY REFERENCES users(id) ON DELETE CASCADE,"
		"granted_at INTEGER NOT NULL);"
		"CREATE TABLE IF NOT EXISTS device_certificates ("
		"device_code_id INTEGER PRIMARY KEY "
		"REFERENCES device_codes(id) ON DELETE CASCADE,"
		"pubkey_sha256 BLOB NOT NULL UNIQUE CHECK(length(pubkey_sha256)=32),"
		"created_at INTEGER NOT NULL,"
		"last_used_at INTEGER);"
		"CREATE UNIQUE INDEX IF NOT EXISTS device_certificates_pubkey "
		"ON device_certificates(pubkey_sha256);"
		"CREATE TABLE IF NOT EXISTS account_invites ("
		"id INTEGER PRIMARY KEY AUTOINCREMENT,"
		"token_hash TEXT NOT NULL UNIQUE CHECK(length(token_hash)=64),"
		"display_name TEXT NOT NULL COLLATE NOCASE,"
		"purpose TEXT NOT NULL DEFAULT 'account' CHECK(purpose IN ('account','device')),"
		"state TEXT NOT NULL DEFAULT 'new' CHECK(state IN ('new','enrolling','active','revoked','expired')),"
		"user_id INTEGER REFERENCES users(id) ON DELETE SET NULL,"
		"device_code_id INTEGER REFERENCES device_codes(id) ON DELETE SET NULL,"
		"bundle_file_name TEXT UNIQUE,"
		"created_by INTEGER REFERENCES users(id) ON DELETE SET NULL,"
		"note TEXT NOT NULL DEFAULT '',created_at INTEGER NOT NULL,expires_at INTEGER NOT NULL,"
		"started_at INTEGER,activated_at INTEGER,revoked_at INTEGER);"
		"CREATE INDEX IF NOT EXISTS account_invites_state_expiry ON account_invites(state,expires_at);";

	if(sqlite3_open_v2(db_path, &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE,
	                   NULL) != SQLITE_OK)
		goto fail;
	sqlite3_busy_timeout(db, 3000);
	if(sqlite3_exec(db, sql, NULL, NULL, &error) != SQLITE_OK)
		goto fail;
	if(!ensure_user_alias_columns(db))
		goto fail;
	sqlite3_close(db);
	return 1;

fail:
	if(error){
		syslog(LOG_ERR, "identity: certificate schema migration failed: %s", error);
		sqlite3_free(error);
	}
	if(db)
		sqlite3_close(db);
	return 0;
}

static int lookup_identity(const char *db_path, const char *pepper,
			   const uint8_t code[PASS_LEN], uint16_t *uid,
			   uint32_t *permissions){
	char digest[65];
	sqlite3 *db = NULL;
	sqlite3_stmt *stmt = NULL;
	int found = 0;

	if(!code_hmac_hex(pepper, code, digest))
		return 0;
	if(sqlite3_open_v2(db_path, &db, SQLITE_OPEN_READWRITE, NULL) != SQLITE_OK)
		goto done;
	sqlite3_busy_timeout(db, 3000);

	const char *identity_sql =
		"SELECT d.user_id FROM device_codes d "
		"JOIN users u ON u.id=d.user_id "
		"WHERE d.code_hash=?1 AND d.revoked_at IS NULL "
		"AND u.status='active'";
	if(sqlite3_prepare_v2(db, identity_sql, -1, &stmt, NULL) != SQLITE_OK)
		goto done;
	sqlite3_bind_text(stmt, 1, digest, -1, SQLITE_TRANSIENT);
	if(sqlite3_step(stmt) != SQLITE_ROW)
		goto done;

	int raw_uid = sqlite3_column_int(stmt, 0);
	if(raw_uid <= 0 || raw_uid >= 0xffff)
		goto done;
	*uid = (uint16_t)raw_uid;
	sqlite3_finalize(stmt);
	stmt = NULL;

	if(!load_permissions(db, raw_uid, permissions))
		goto done;

	if(sqlite3_prepare_v2(db,
	   "UPDATE device_codes SET last_used_at=strftime('%s','now') "
	   "WHERE code_hash=?1", -1, &stmt, NULL) == SQLITE_OK){
		sqlite3_bind_text(stmt, 1, digest, -1, SQLITE_TRANSIENT);
		(void)sqlite3_step(stmt);
	}
	found = 1;

done:
	if(stmt) sqlite3_finalize(stmt);
	if(db) sqlite3_close(db);
	return found;
}

static void append_device_audit_db(sqlite3 *db, int uid, const char *event,
                                   int device_code_id){
	sqlite3_stmt *stmt = NULL;
	char detail[48];
	if(!db || uid <= 0 || !event || device_code_id <= 0)
		return;
	snprintf(detail, sizeof(detail), "device=%d", device_code_id);
	if(sqlite3_prepare_v2(db,
	   "INSERT INTO audit_log(user_id,event,remote_ip,detail,created_at) "
	   "VALUES(?1,?2,NULL,?3,strftime('%s','now'))",
	   -1, &stmt, NULL) != SQLITE_OK)
		return;
	sqlite3_bind_int(stmt, 1, uid);
	sqlite3_bind_text(stmt, 2, event, -1, SQLITE_STATIC);
	sqlite3_bind_text(stmt, 3, detail, -1, SQLITE_TRANSIENT);
	(void)sqlite3_step(stmt);
	sqlite3_finalize(stmt);
}


static int lookup_display_name_width(const char *db_path, uint16_t uid, uint8_t width,
                                     char out[DISPLAY_NAME_MAX + 1]){
	sqlite3 *db = NULL;
	sqlite3_stmt *stmt = NULL;
	int found = 0;
	out[0] = 0;
	if(uid == 0 || uid == 0xffff) return 0;
	if(width < 1) width = 1;
	if(width > DISPLAY_NAME_MAX) width = DISPLAY_NAME_MAX;
	if(sqlite3_open_v2(db_path, &db, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK)
		goto done;
	sqlite3_busy_timeout(db, 3000);
	if(sqlite3_prepare_v2(db,
	   "SELECT display_name,display_name_10,display_name_7,display_name_4 "
	   "FROM users WHERE id=?1 AND status='active' LIMIT 1",
	   -1, &stmt, NULL) != SQLITE_OK) goto done;
	sqlite3_bind_int(stmt, 1, uid);
	if(sqlite3_step(stmt) == SQLITE_ROW){
		const char *candidate[4] = {
			(const char*)sqlite3_column_text(stmt, 0),
			(const char*)sqlite3_column_text(stmt, 1),
			(const char*)sqlite3_column_text(stmt, 2),
			(const char*)sqlite3_column_text(stmt, 3),
		};
		const char *best = NULL;
		size_t best_len = 0;
		/* Preserve the historical 13-column identity view for any legacy row
		 * whose display_name predates current signup validation. */
		if(width == DISPLAY_NAME_MAX && candidate[0] && candidate[0][0]){
			best = candidate[0];
			best_len = strlen(best);
			if(best_len > width) best_len = width;
		}
		for(unsigned i = 0; !best && i < 4; ++i){
			if(!candidate[i] || !candidate[i][0]) continue;
			size_t n = strlen(candidate[i]);
			if(n <= width && n > best_len){ best = candidate[i]; best_len = n; }
		}
		if(!best){
			best = candidate[3] && candidate[3][0] ? candidate[3] : candidate[0];
			best_len = best ? strlen(best) : 0;
			if(best_len > width) best_len = width;
		}
		if(best && best_len){
			memcpy(out, best, best_len);
			out[best_len] = 0;
			found = 1;
		}
	}
 done:
	if(stmt) sqlite3_finalize(stmt);
	if(db) sqlite3_close(db);
	return found;
}

static int lookup_display_name(const char *db_path, uint16_t uid,
                               char out[DISPLAY_NAME_MAX + 1]){
	return lookup_display_name_width(db_path, uid, DISPLAY_NAME_MAX, out);
}

static int lookup_certificate_identity(const char *db_path,
				       const uint8_t pubkey_sha256[PUBKEY_SHA256_LEN],
				       uint16_t *uid, uint32_t *permissions){
	sqlite3 *db = NULL;
	sqlite3_stmt *stmt = NULL;
	int found = 0;
	int transaction = 0;
	int device_code_id = 0;
	int raw_uid = 0;
	int has_invite = 0;
	int invite_active = 0;
	int live_enrollment = 0;
	int replaces_device_code_id = 0;

	if(sqlite3_open_v2(db_path, &db, SQLITE_OPEN_READWRITE, NULL) != SQLITE_OK)
		goto done;
	sqlite3_busy_timeout(db, 3000);
	sqlite3_exec(db, "PRAGMA foreign_keys=ON", NULL, NULL, NULL);
	if(sqlite3_exec(db, "BEGIN IMMEDIATE", NULL, NULL, NULL) != SQLITE_OK)
		goto done;
	transaction = 1;

	/* A legacy/established device has no invitation row and may authenticate for
	 * an active account.  Invite-created devices are deliberately stricter: an
	 * active invitation is established, while a live ENROLLING invitation gets
	 * exactly one chance to prove possession and become established atomically.
	 * Revoked/expired invite candidates never inherit trust merely because their
	 * owning account is already active. */
	const char *identity_sql =
		"SELECT d.id,d.user_id,u.status,"
		"CASE WHEN i.id IS NULL THEN 0 ELSE 1 END,"
		"CASE WHEN i.state='active' THEN 1 ELSE 0 END,"
		"CASE WHEN i.state='enrolling' AND i.expires_at>=strftime('%s','now') "
		"THEN 1 ELSE 0 END,COALESCE(i.replaces_device_code_id,0) "
		"FROM device_certificates c "
		"JOIN device_codes d ON d.id=c.device_code_id "
		"JOIN users u ON u.id=d.user_id "
		"LEFT JOIN account_invites i ON i.device_code_id=d.id "
		"WHERE c.pubkey_sha256=?1 AND d.revoked_at IS NULL "
		"AND (u.status='active' OR u.status='pending') "
		"ORDER BY i.id DESC LIMIT 1";
	if(sqlite3_prepare_v2(db, identity_sql, -1, &stmt, NULL) != SQLITE_OK)
		goto done;
	sqlite3_bind_blob(stmt, 1, pubkey_sha256, PUBKEY_SHA256_LEN, SQLITE_TRANSIENT);
	if(sqlite3_step(stmt) != SQLITE_ROW)
		goto done;

	device_code_id = sqlite3_column_int(stmt, 0);
	raw_uid = sqlite3_column_int(stmt, 1);
	const unsigned char *status = sqlite3_column_text(stmt, 2);
	has_invite = sqlite3_column_int(stmt, 3);
	invite_active = sqlite3_column_int(stmt, 4);
	live_enrollment = sqlite3_column_int(stmt, 5);
	replaces_device_code_id = sqlite3_column_int(stmt, 6);
	if(device_code_id <= 0 || raw_uid <= 0 || raw_uid >= 0xffff || !status)
		goto done;
	if(strcmp((const char*)status, "pending") == 0){
		if(!live_enrollment)
			goto done;
	}else if(strcmp((const char*)status, "active") == 0){
		if(has_invite && !invite_active && !live_enrollment)
			goto done;
	}else{
		goto done;
	}
	*uid = (uint16_t)raw_uid;
	sqlite3_finalize(stmt);
	stmt = NULL;

	if(live_enrollment){
		/* A replacement never disables the old credential until this new key has
		 * successfully reached Identity.  Verify the target is still live while
		 * holding the IMMEDIATE transaction lock, then revoke it in the same
		 * commit that activates the replacement invitation. */
		if(replaces_device_code_id > 0){
			if(replaces_device_code_id == device_code_id)
				goto done;
			if(sqlite3_prepare_v2(db,
			   "SELECT 1 FROM device_codes WHERE id=?1 AND user_id=?2 "
			   "AND revoked_at IS NULL", -1, &stmt, NULL) != SQLITE_OK)
				goto done;
			sqlite3_bind_int(stmt, 1, replaces_device_code_id);
			sqlite3_bind_int(stmt, 2, raw_uid);
			if(sqlite3_step(stmt) != SQLITE_ROW)
				goto done;
			sqlite3_finalize(stmt);
			stmt = NULL;
		}

		if(sqlite3_prepare_v2(db,
		   "UPDATE users SET status='active',updated_at=strftime('%s','now') "
		   "WHERE id=?1 AND status='pending'", -1, &stmt, NULL) != SQLITE_OK)
			goto done;
		sqlite3_bind_int(stmt, 1, raw_uid);
		if(sqlite3_step(stmt) != SQLITE_DONE)
			goto done;
		sqlite3_finalize(stmt);
		stmt = NULL;

		if(sqlite3_prepare_v2(db,
		   "UPDATE account_invites SET state='active',activated_at=strftime('%s','now') "
		   "WHERE user_id=?1 AND device_code_id=?2 AND state='enrolling' "
		   "AND expires_at>=strftime('%s','now')", -1, &stmt, NULL) != SQLITE_OK)
			goto done;
		sqlite3_bind_int(stmt, 1, raw_uid);
		sqlite3_bind_int(stmt, 2, device_code_id);
		if(sqlite3_step(stmt) != SQLITE_DONE)
			goto done;
		sqlite3_finalize(stmt);
		stmt = NULL;
		/* Do not rely on sqlite3_changes(): some small host test shims omit it. */
		if(sqlite3_prepare_v2(db,
		   "SELECT state FROM account_invites WHERE user_id=?1 AND device_code_id=?2",
		   -1, &stmt, NULL) != SQLITE_OK)
			goto done;
		sqlite3_bind_int(stmt, 1, raw_uid);
		sqlite3_bind_int(stmt, 2, device_code_id);
		if(sqlite3_step(stmt) != SQLITE_ROW ||
		   strcmp((const char*)sqlite3_column_text(stmt, 0), "active") != 0)
			goto done;
		sqlite3_finalize(stmt);
		stmt = NULL;

		if(replaces_device_code_id > 0){
			if(sqlite3_prepare_v2(db,
			   "UPDATE device_codes SET revoked_at=strftime('%s','now') "
			   "WHERE id=?1 AND user_id=?2 AND revoked_at IS NULL",
			   -1, &stmt, NULL) != SQLITE_OK)
				goto done;
			sqlite3_bind_int(stmt, 1, replaces_device_code_id);
			sqlite3_bind_int(stmt, 2, raw_uid);
			if(sqlite3_step(stmt) != SQLITE_DONE)
				goto done;
			sqlite3_finalize(stmt);
			stmt = NULL;
			/* Legacy web-issued certificate bundles, if any, must not remain
			 * downloadable after their device has been transactionally replaced. */
			if(sqlite3_prepare_v2(db,
			   "UPDATE device_certificate_downloads SET token_hash=NULL,"
			   "expires_at=strftime('%s','now')-1 WHERE device_code_id=?1",
			   -1, &stmt, NULL) == SQLITE_OK){
				sqlite3_bind_int(stmt, 1, replaces_device_code_id);
				(void)sqlite3_step(stmt);
			}
			sqlite3_finalize(stmt);
			stmt = NULL;
			append_device_audit_db(db, raw_uid, "device.replacement_old_revoked",
			                       replaces_device_code_id);
			append_device_audit_db(db, raw_uid, "device.replacement_activated",
			                       device_code_id);
		}else{
			append_device_audit_db(db, raw_uid, "account.invite_activated",
			                       device_code_id);
		}
	}

	if(!load_permissions(db, raw_uid, permissions))
		goto done;

	if(sqlite3_prepare_v2(db,
	   "UPDATE device_certificates SET last_used_at=strftime('%s','now') "
	   "WHERE device_code_id=?1", -1, &stmt, NULL) == SQLITE_OK){
		sqlite3_bind_int(stmt, 1, device_code_id);
		(void)sqlite3_step(stmt);
	}
	sqlite3_finalize(stmt);
	stmt = NULL;

	if(sqlite3_prepare_v2(db,
	   "UPDATE device_codes SET last_used_at=strftime('%s','now') WHERE id=?1",
	   -1, &stmt, NULL) == SQLITE_OK){
		sqlite3_bind_int(stmt, 1, device_code_id);
		(void)sqlite3_step(stmt);
	}
	sqlite3_finalize(stmt);
	stmt = NULL;
	append_device_audit_db(db, raw_uid, "device.certificate_login", device_code_id);
	if(sqlite3_exec(db, "COMMIT", NULL, NULL, NULL) != SQLITE_OK)
		goto done;
	transaction = 0;
	found = 1;

done:
	if(stmt) sqlite3_finalize(stmt);
	if(transaction && db)
		sqlite3_exec(db, "ROLLBACK", NULL, NULL, NULL);
	if(db) sqlite3_close(db);
	return found;
}

static int bind_certificate_identity(const char *db_path, const char *pepper,
				     const uint8_t pubkey_sha256[PUBKEY_SHA256_LEN],
				     const uint8_t code[PASS_LEN], uint16_t *uid,
				     uint32_t *permissions){
	char digest[65];
	sqlite3 *db = NULL;
	sqlite3_stmt *stmt = NULL;
	int found = 0;
	int transaction = 0;
	int device_code_id = 0;
	int raw_uid = 0;
	int new_binding = 0;

	if(!memcmp(code, "00000000", PASS_LEN))
		return 0;
	if(!code_hmac_hex(pepper, code, digest))
		return 0;
	if(sqlite3_open_v2(db_path, &db, SQLITE_OPEN_READWRITE, NULL) != SQLITE_OK)
		goto done;
	sqlite3_busy_timeout(db, 3000);
	sqlite3_exec(db, "PRAGMA foreign_keys=ON", NULL, NULL, NULL);
	if(sqlite3_exec(db, "BEGIN IMMEDIATE", NULL, NULL, NULL) != SQLITE_OK)
		goto done;
	transaction = 1;

	const char *device_sql =
		"SELECT d.id,d.user_id FROM device_codes d "
		"JOIN users u ON u.id=d.user_id "
		"WHERE d.code_hash=?1 AND d.revoked_at IS NULL "
		"AND u.status='active'";
	if(sqlite3_prepare_v2(db, device_sql, -1, &stmt, NULL) != SQLITE_OK)
		goto done;
	sqlite3_bind_text(stmt, 1, digest, -1, SQLITE_TRANSIENT);
	if(sqlite3_step(stmt) != SQLITE_ROW)
		goto done;
	device_code_id = sqlite3_column_int(stmt, 0);
	raw_uid = sqlite3_column_int(stmt, 1);
	if(device_code_id <= 0 || raw_uid <= 0 || raw_uid >= 0xffff)
		goto done;
	sqlite3_finalize(stmt);
	stmt = NULL;

	/* A public key already bound elsewhere may never be moved by presenting a
	 * different device code. */
	if(sqlite3_prepare_v2(db,
	   "SELECT device_code_id FROM device_certificates WHERE pubkey_sha256=?1",
	   -1, &stmt, NULL) != SQLITE_OK)
		goto done;
	sqlite3_bind_blob(stmt, 1, pubkey_sha256, PUBKEY_SHA256_LEN, SQLITE_TRANSIENT);
	int step = sqlite3_step(stmt);
	if(step == SQLITE_ROW){
		if(sqlite3_column_int(stmt, 0) != device_code_id)
			goto done;
	}else if(step != SQLITE_DONE){
		goto done;
	}
	sqlite3_finalize(stmt);
	stmt = NULL;

	/* Likewise, an existing device code cannot silently be re-keyed. */
	if(sqlite3_prepare_v2(db,
	   "SELECT pubkey_sha256 FROM device_certificates WHERE device_code_id=?1",
	   -1, &stmt, NULL) != SQLITE_OK)
		goto done;
	sqlite3_bind_int(stmt, 1, device_code_id);
	step = sqlite3_step(stmt);
	if(step == SQLITE_ROW){
		const void *existing = sqlite3_column_blob(stmt, 0);
		int existing_len = sqlite3_column_bytes(stmt, 0);
		if(existing_len != PUBKEY_SHA256_LEN || !existing ||
		   memcmp(existing, pubkey_sha256, PUBKEY_SHA256_LEN) != 0)
			goto done;
	}else if(step == SQLITE_DONE){
		sqlite3_finalize(stmt);
		stmt = NULL;
		if(sqlite3_prepare_v2(db,
		   "INSERT INTO device_certificates"
		   "(device_code_id,pubkey_sha256,created_at,last_used_at) "
		   "VALUES(?1,?2,strftime('%s','now'),strftime('%s','now'))",
		   -1, &stmt, NULL) != SQLITE_OK)
			goto done;
		sqlite3_bind_int(stmt, 1, device_code_id);
		sqlite3_bind_blob(stmt, 2, pubkey_sha256, PUBKEY_SHA256_LEN, SQLITE_TRANSIENT);
		if(sqlite3_step(stmt) != SQLITE_DONE)
			goto done;
		new_binding = 1;
	}else{
		goto done;
	}
	sqlite3_finalize(stmt);
	stmt = NULL;

	if(!load_permissions(db, raw_uid, permissions))
		goto done;

	if(sqlite3_prepare_v2(db,
	   "UPDATE device_certificates SET last_used_at=strftime('%s','now') "
	   "WHERE device_code_id=?1", -1, &stmt, NULL) == SQLITE_OK){
		sqlite3_bind_int(stmt, 1, device_code_id);
		(void)sqlite3_step(stmt);
	}
	sqlite3_finalize(stmt);
	stmt = NULL;
	if(sqlite3_prepare_v2(db,
	   "UPDATE device_codes SET last_used_at=strftime('%s','now') WHERE id=?1",
	   -1, &stmt, NULL) == SQLITE_OK){
		sqlite3_bind_int(stmt, 1, device_code_id);
		(void)sqlite3_step(stmt);
	}
	sqlite3_finalize(stmt);
	stmt = NULL;

	if(new_binding)
		append_device_audit_db(db, raw_uid, "device.certificate_associated", device_code_id);

	if(sqlite3_exec(db, "COMMIT", NULL, NULL, NULL) != SQLITE_OK)
		goto done;
	transaction = 0;
	*uid = (uint16_t)raw_uid;
	found = 1;

done:
	if(stmt) sqlite3_finalize(stmt);
	if(transaction)
		(void)sqlite3_exec(db, "ROLLBACK", NULL, NULL, NULL);
	if(db) sqlite3_close(db);
	return found;
}

static void append_room_audit(const char *db_path, int succeeded, uint16_t uid,
			      const char *remote_ip){
	sqlite3 *db = NULL;
	sqlite3_stmt *stmt = NULL;
	if(sqlite3_open_v2(db_path, &db, SQLITE_OPEN_READWRITE, NULL) != SQLITE_OK)
		goto done;
	sqlite3_busy_timeout(db, 3000);
	if(sqlite3_prepare_v2(db,
	   "INSERT INTO audit_log(user_id,event,remote_ip,detail,created_at) "
	   "VALUES(?1,?2,?3,NULL,strftime('%s','now'))",
	   -1, &stmt, NULL) != SQLITE_OK)
		goto done;
	if(succeeded && uid > 0 && uid < 0xffff)
		sqlite3_bind_int(stmt, 1, uid);
	else
		sqlite3_bind_null(stmt, 1);
	sqlite3_bind_text(stmt, 2,
		succeeded ? "room.login_succeeded" : "room.login_failed",
		-1, SQLITE_STATIC);
	sqlite3_bind_text(stmt, 3, remote_ip, -1, SQLITE_TRANSIENT);
	if(sqlite3_step(stmt) != SQLITE_DONE)
		syslog(LOG_WARNING, "identity: could not append Room login audit event");

done:
	if(stmt) sqlite3_finalize(stmt);
	if(db) sqlite3_close(db);
}

static int make_listener(void){
#if IDENTITY_TCP_PORT == 0
	unlink(SOCK_PATH);
	int sock = socket(AF_UNIX, SOCK_STREAM, 0);
	if(sock < 0)
		return -1;
	struct sockaddr_un addr;
	memset(&addr, 0, sizeof(addr));
	addr.sun_family = AF_UNIX;
	strncpy(addr.sun_path, SOCK_PATH, sizeof(addr.sun_path) - 1);
	if(bind(sock, (struct sockaddr*)&addr, sizeof(addr)) != 0){
		close(sock);
		return -1;
	}
	if(chmod(SOCK_PATH, 0660) != 0){
		close(sock);
		return -1;
	}
#else
	int sock = socket(AF_INET, SOCK_STREAM, 0);
	if(sock < 0)
		return -1;
	int one = 1;
	setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
	struct sockaddr_in addr;
	memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_port = htons(IDENTITY_TCP_PORT);
	addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	if(bind(sock, (struct sockaddr*)&addr, sizeof(addr)) != 0){
		close(sock);
		return -1;
	}
#endif
	if(listen(sock, 16) != 0){
		close(sock);
		return -1;
	}
	return sock;
}

int main(void){
	const char *db_path = getenv("UZENET_DB_PATH");
	const char *pepper = getenv("UZENET_DEVICE_PEPPER");
	if(!db_path || !db_path[0])
		db_path = DB_PATH;
	if(!pepper || strlen(pepper) < 32){
		fprintf(stderr, "UZENET_DEVICE_PEPPER must contain at least 32 characters\n");
		return 1;
	}

	/* A peer that disconnects before its reply must not kill the daemon. */
	signal(SIGPIPE, SIG_IGN);

	openlog("uzenet-identity", LOG_PID | LOG_NDELAY, LOG_DAEMON);
	if(!ensure_certificate_schema(db_path))
		return 1;
	int listener = make_listener();
	if(listener < 0){
		syslog(LOG_ERR, "identity listener failed: %s", strerror(errno));
		return 1;
	}

	for(;;){
		int client = accept(listener, NULL, NULL);
		if(client < 0){
			if(errno == EINTR || errno == ECONNABORTED || errno == EPROTO)
				continue;
			if(errno == EMFILE || errno == ENFILE || errno == ENOBUFS || errno == ENOMEM){
				syslog(LOG_WARNING, "identity accept: %s", strerror(errno));
				struct timespec backoff = { .tv_sec = 0, .tv_nsec = 100000000L };
				(void)nanosleep(&backoff, NULL);
				continue;
			}
			syslog(LOG_ERR, "identity accept failed: %s", strerror(errno));
			close(listener);
			return 1;	/* non-zero so systemd Restart=on-failure brings it back */
		}
		struct timeval io_timeout = { .tv_sec = CLIENT_IO_TIMEOUT_SEC, .tv_usec = 0 };
		(void)setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &io_timeout, sizeof(io_timeout));
		(void)setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, &io_timeout, sizeof(io_timeout));

		uint8_t code[PASS_LEN];
		uint16_t uid = 0;
		uint32_t permissions = 0;
		int valid = read_full(client, code, sizeof(code));
		if(valid && !memcmp(code, AUDIT_MAGIC, PASS_LEN)){
				uint8_t header[4];
				char remote_ip[64];
				if(read_full(client, header, sizeof(header))
				   && header[3] > 0 && header[3] < sizeof(remote_ip)
				   && read_full(client, (uint8_t*)remote_ip, header[3])){
					remote_ip[header[3]] = '\0';
					uint16_t audit_uid =
						(uint16_t)(((uint16_t)header[1] << 8) | header[2]);
					append_room_audit(db_path, header[0] == 1, audit_uid, remote_ip);
				}
				close(client);
				continue;
			}
        if(valid && !memcmp(code, "UZFNAM01", PASS_LEN)){
            uint8_t req[2], reply[9] = {0};
            sqlite3 *db = NULL;
            sqlite3_stmt *stmt = NULL;
            if(read_full(client, req, sizeof(req)) &&
               sqlite3_open_v2(db_path, &db, SQLITE_OPEN_READONLY, NULL) == SQLITE_OK &&
               sqlite3_prepare_v2(db, "SELECT fujinet_name FROM users WHERE id=? AND status='active'", -1, &stmt, NULL) == SQLITE_OK){
                sqlite3_bind_int(stmt, 1, ((unsigned)req[0] << 8) | req[1]);
                if(sqlite3_step(stmt) == SQLITE_ROW){
                    const char *name = (const char*)sqlite3_column_text(stmt, 0);
                    size_t n = name ? strlen(name) : 0;
                    if(n <= 8){ reply[0] = (uint8_t)n; memcpy(reply + 1, name ? name : "", n); }
                }
            }
            if(stmt) sqlite3_finalize(stmt);
            if(db) sqlite3_close(db);
            (void)write_full(client, reply, sizeof(reply));
            close(client);
            continue;
        }
		if(valid && !memcmp(code, NAME_WIDTH_QUERY_MAGIC, PASS_LEN)){
			uint8_t req[3];
			char name[DISPLAY_NAME_MAX + 1];
			valid = read_full(client, req, sizeof(req));
			if(valid){
				uint16_t name_uid = (uint16_t)(((uint16_t)req[0] << 8) | req[1]);
				valid = lookup_display_name_width(db_path, name_uid, req[2], name);
			}
			if(valid){
				uint8_t reply[1 + DISPLAY_NAME_MAX] = {0};
				size_t n = strlen(name);
				if(n > DISPLAY_NAME_MAX) n = DISPLAY_NAME_MAX;
				reply[0] = (uint8_t)n;
				memcpy(reply + 1, name, n);
				(void)write_full(client, reply, sizeof(reply));
			}
			close(client);
			continue;
		}
		if(valid && !memcmp(code, NAME_QUERY_MAGIC, PASS_LEN)){
			uint8_t ub[2];
			char name[DISPLAY_NAME_MAX + 1];
			valid = read_full(client, ub, sizeof(ub));
			if(valid){
				uint16_t name_uid = (uint16_t)(((uint16_t)ub[0] << 8) | ub[1]);
				valid = lookup_display_name(db_path, name_uid, name);
			}
			if(valid){
				uint8_t reply[1 + DISPLAY_NAME_MAX] = {0};
				size_t n = strlen(name);
				if(n > DISPLAY_NAME_MAX) n = DISPLAY_NAME_MAX;
				reply[0] = (uint8_t)n;
				memcpy(reply + 1, name, n);
				(void)write_full(client, reply, sizeof(reply));
			}
			close(client);
			continue;
		}
		if(valid && !memcmp(code, CERT_QUERY_MAGIC, PASS_LEN)){
			uint8_t pubkey_sha256[PUBKEY_SHA256_LEN];
			valid = read_full(client, pubkey_sha256, sizeof(pubkey_sha256));
			if(valid)
				valid = lookup_certificate_identity(db_path, pubkey_sha256,
								    &uid, &permissions);
		}else if(valid && !memcmp(code, CERT_BIND_MAGIC, PASS_LEN)){
			uint8_t pubkey_sha256[PUBKEY_SHA256_LEN];
			uint8_t bind_code[PASS_LEN];
			valid = read_full(client, pubkey_sha256, sizeof(pubkey_sha256)) &&
				read_full(client, bind_code, sizeof(bind_code));
			for(unsigned i = 0; valid && i < sizeof(bind_code); ++i){
				if(bind_code[i] < '0' || bind_code[i] > '9')
					valid = 0;
			}
			if(valid)
				valid = bind_certificate_identity(db_path, pepper, pubkey_sha256,
								  bind_code, &uid, &permissions);
		}else{
			for(unsigned i = 0; valid && i < sizeof(code); ++i)
			if(code[i] < '0' || code[i] > '9')
				valid = 0;

			if(valid && !memcmp(code, "00000000", PASS_LEN)){
				uid = 0xffff;
			}else if(valid){
				valid = lookup_identity(db_path, pepper, code, &uid, &permissions);
			}
		}

		if(valid){
			uint8_t reply[6] = {
				(uint8_t)(uid >> 8), (uint8_t)uid,
				(uint8_t)(permissions >> 24), (uint8_t)(permissions >> 16),
				(uint8_t)(permissions >> 8), (uint8_t)permissions
			};
			(void)write_full(client, reply, sizeof(reply));
		}
		close(client);
	}

	close(listener);
	return 0;
}
