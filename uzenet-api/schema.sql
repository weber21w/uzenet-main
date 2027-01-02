PRAGMA foreign_keys = ON;
PRAGMA journal_mode = WAL;

CREATE TABLE IF NOT EXISTS schema_meta (
	key TEXT PRIMARY KEY,
	value TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS users (
	id INTEGER PRIMARY KEY AUTOINCREMENT CHECK(id > 0 AND id < 65535),
	-- Verified web signup email; legacy/invited accounts may use synthetic values.
	email TEXT COLLATE NOCASE UNIQUE,
	display_name TEXT NOT NULL COLLATE NOCASE UNIQUE,
	display_name_10 TEXT NOT NULL DEFAULT '' COLLATE NOCASE CHECK(length(display_name_10) <= 10),
	display_name_7 TEXT NOT NULL DEFAULT '' COLLATE NOCASE CHECK(length(display_name_7) <= 7),
	display_name_4 TEXT NOT NULL DEFAULT '' COLLATE NOCASE CHECK(length(display_name_4) <= 4),
    fujinet_name TEXT NOT NULL DEFAULT '' COLLATE NOCASE,
	password_hash TEXT NOT NULL,
	status TEXT NOT NULL DEFAULT 'active'
		CHECK(status IN ('pending','active','suspended')),
	email_verified_at INTEGER,
	created_at INTEGER NOT NULL,
	updated_at INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS user_permissions (
	user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
	permission TEXT NOT NULL,
	granted_at INTEGER NOT NULL,
	PRIMARY KEY(user_id, permission)
);

-- Founders are deliberately separate from the editable permission table.
-- They always receive every known permission and cannot be changed by the
-- web administration API. Founder designation is a local server operation.
CREATE TABLE IF NOT EXISTS account_founders (
	user_id INTEGER PRIMARY KEY REFERENCES users(id) ON DELETE CASCADE,
	granted_at INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS device_codes (
	id INTEGER PRIMARY KEY AUTOINCREMENT,
	user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
	label TEXT NOT NULL,
	code_hash TEXT NOT NULL UNIQUE,
	code_last4 TEXT NOT NULL,
	created_at INTEGER NOT NULL,
	last_used_at INTEGER,
	revoked_at INTEGER
);

CREATE INDEX IF NOT EXISTS device_codes_user
	ON device_codes(user_id, revoked_at);

-- A TLS client key can be associated with one existing device code.  The
-- certificate itself is deliberately not stored: Room identifies the ESP by
-- SHA-256 of the certificate public key, and TLS proves possession of the
-- corresponding private key on every connection.
CREATE TABLE IF NOT EXISTS device_certificates (
	device_code_id INTEGER PRIMARY KEY
		REFERENCES device_codes(id) ON DELETE CASCADE,
	pubkey_sha256 BLOB NOT NULL UNIQUE CHECK(length(pubkey_sha256) = 32),
	certificate_serial TEXT,
	not_before_at INTEGER,
	not_after_at INTEGER,
	created_at INTEGER NOT NULL,
	last_used_at INTEGER
);

CREATE UNIQUE INDEX IF NOT EXISTS device_certificates_pubkey
	ON device_certificates(pubkey_sha256);
CREATE INDEX IF NOT EXISTS device_certificates_expiry
	ON device_certificates(not_after_at);

-- One-time downloadable ESP8266 credential bundle issued when a device code is
-- created.  The private key itself lives only in a mode-0600 temporary file;
-- this row stores a digest of the download token and forgets both token/file
-- references after download or expiry while retaining issuance history.
CREATE TABLE IF NOT EXISTS device_certificate_downloads (
	device_code_id INTEGER PRIMARY KEY
		REFERENCES device_codes(id) ON DELETE CASCADE,
	token_hash BLOB UNIQUE CHECK(token_hash IS NULL OR length(token_hash) = 32),
	file_name TEXT UNIQUE,
	created_at INTEGER NOT NULL,
	expires_at INTEGER NOT NULL,
	downloaded_at INTEGER
);

CREATE INDEX IF NOT EXISTS device_certificate_downloads_expiry
	ON device_certificate_downloads(downloaded_at, expires_at);

CREATE TABLE IF NOT EXISTS account_recovery_codes (
	user_id INTEGER PRIMARY KEY REFERENCES users(id) ON DELETE CASCADE,
	code_hash TEXT NOT NULL UNIQUE,
	created_at INTEGER NOT NULL
);

-- Human-approved, one-use console enrollment invitations.  Only an HMAC digest
-- of the forum/PM code is retained.  An ENROLLING row owns exactly one pending
-- account/device/credential bundle so retries after reset or power loss resume
-- the same enrollment instead of minting another identity.
CREATE TABLE IF NOT EXISTS account_invites (
	id INTEGER PRIMARY KEY AUTOINCREMENT,
	token_hash TEXT NOT NULL UNIQUE CHECK(length(token_hash) = 64),
	display_name TEXT NOT NULL COLLATE NOCASE,
	purpose TEXT NOT NULL DEFAULT 'account' CHECK(purpose IN ('account','device')),
	state TEXT NOT NULL DEFAULT 'new'
		CHECK(state IN ('new','enrolling','active','revoked','expired')),
	user_id INTEGER REFERENCES users(id) ON DELETE SET NULL,
	device_code_id INTEGER REFERENCES device_codes(id) ON DELETE SET NULL,
	replaces_device_code_id INTEGER REFERENCES device_codes(id) ON DELETE SET NULL,
	bundle_file_name TEXT UNIQUE,
	created_by INTEGER REFERENCES users(id) ON DELETE SET NULL,
	note TEXT NOT NULL DEFAULT '',
	device_label TEXT NOT NULL DEFAULT '',
	created_at INTEGER NOT NULL,
	expires_at INTEGER NOT NULL,
	started_at INTEGER,
	activated_at INTEGER,
	revoked_at INTEGER
);

CREATE INDEX IF NOT EXISTS account_invites_state_expiry
	ON account_invites(state, expires_at);
CREATE INDEX IF NOT EXISTS account_invites_display
	ON account_invites(display_name, state);
CREATE INDEX IF NOT EXISTS account_invites_replacement
	ON account_invites(replaces_device_code_id, state);

CREATE TABLE IF NOT EXISTS rate_limits (
	scope TEXT NOT NULL,
	identity_key TEXT NOT NULL,
	window_start INTEGER NOT NULL,
	attempt_count INTEGER NOT NULL,
	PRIMARY KEY(scope, identity_key)
);

CREATE TABLE IF NOT EXISTS geoip_cache (
	remote_ip TEXT PRIMARY KEY,
	status TEXT NOT NULL CHECK(status IN ('ok','private','error')),
	country_code TEXT,
	country TEXT,
	region TEXT,
	city TEXT,
	latitude REAL,
	longitude REAL,
	timezone TEXT,
	asn INTEGER,
	organization TEXT,
	checked_at INTEGER NOT NULL,
	error TEXT
);

CREATE TABLE IF NOT EXISTS audit_log (
	id INTEGER PRIMARY KEY AUTOINCREMENT,
	user_id INTEGER REFERENCES users(id) ON DELETE SET NULL,
	event TEXT NOT NULL,
	remote_ip TEXT,
	detail TEXT,
	geo_status TEXT,
	country_code TEXT,
	country TEXT,
	region TEXT,
	city TEXT,
	latitude REAL,
	longitude REAL,
	timezone TEXT,
	asn INTEGER,
	organization TEXT,
	geo_checked_at INTEGER,
	created_at INTEGER NOT NULL
);

CREATE INDEX IF NOT EXISTS audit_log_created
	ON audit_log(created_at DESC);

-- The admin user list looks up each account's latest successful login.
-- Keep that lookup bounded as unrelated audit events accumulate.
CREATE INDEX IF NOT EXISTS audit_log_user_event_created
	ON audit_log(user_id,event,created_at DESC);

CREATE TABLE IF NOT EXISTS lichess_accounts (
	user_id INTEGER PRIMARY KEY REFERENCES users(id) ON DELETE CASCADE,
	lichess_user_id TEXT NOT NULL,
	lichess_username TEXT NOT NULL,
	token_ciphertext TEXT NOT NULL,
	scopes TEXT NOT NULL,
	connected_at INTEGER NOT NULL,
	updated_at INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS lichess_default_account (
	id INTEGER PRIMARY KEY CHECK(id = 1),
	lichess_user_id TEXT NOT NULL,
	lichess_username TEXT NOT NULL,
	token_ciphertext TEXT NOT NULL,
	scopes TEXT NOT NULL,
	connected_at INTEGER NOT NULL,
	updated_at INTEGER NOT NULL
);

-- Official latest ROM catalog. There is exactly one current file for each
-- 8-byte Room ROM identity. Replacing a catalog entry selects a new current
-- release while official_rom_releases retains previous verified binaries.
CREATE TABLE IF NOT EXISTS official_roms (
	id INTEGER PRIMARY KEY AUTOINCREMENT,
	room_rom_id TEXT NOT NULL UNIQUE CHECK(length(room_rom_id) = 8),
	build INTEGER NOT NULL DEFAULT 1 CHECK(build >= 1 AND build <= 4294967295),
	title TEXT NOT NULL,
	version TEXT NOT NULL DEFAULT '',
	description TEXT NOT NULL DEFAULT '',
	file_name TEXT NOT NULL COLLATE NOCASE UNIQUE,
	stored_name TEXT NOT NULL UNIQUE,
	file_size INTEGER NOT NULL CHECK(file_size >= 0),
	sha256 TEXT NOT NULL CHECK(length(sha256) = 64),
	uploaded_by INTEGER REFERENCES users(id) ON DELETE SET NULL,
	published INTEGER NOT NULL DEFAULT 1 CHECK(published IN (0,1)),
	release_notes TEXT NOT NULL DEFAULT '',
	created_at INTEGER NOT NULL,
	updated_at INTEGER NOT NULL
);

CREATE INDEX IF NOT EXISTS official_roms_updated
	ON official_roms(updated_at DESC);

-- Immutable release history for official ROMs. The official_roms row points at
-- the currently selected release; old release files remain available to admins
-- for inspection/rollback until the catalog entry itself is permanently deleted.
CREATE TABLE IF NOT EXISTS official_rom_releases (
	id INTEGER PRIMARY KEY AUTOINCREMENT,
	rom_id INTEGER NOT NULL REFERENCES official_roms(id) ON DELETE CASCADE,
	room_rom_id TEXT NOT NULL CHECK(length(room_rom_id) = 8),
	build INTEGER NOT NULL CHECK(build >= 1 AND build <= 4294967295),
	version TEXT NOT NULL DEFAULT '',
	release_notes TEXT NOT NULL DEFAULT '',
	file_name TEXT NOT NULL,
	stored_name TEXT NOT NULL UNIQUE,
	file_size INTEGER NOT NULL CHECK(file_size >= 0),
	sha256 TEXT NOT NULL CHECK(length(sha256) = 64),
	uploaded_by INTEGER REFERENCES users(id) ON DELETE SET NULL,
	created_at INTEGER NOT NULL,
	UNIQUE(rom_id,build)
);

CREATE INDEX IF NOT EXISTS official_rom_releases_rom
	ON official_rom_releases(rom_id,build DESC);

CREATE INDEX IF NOT EXISTS official_rom_releases_sha256
	ON official_rom_releases(sha256);


-- Per-game Elo ratings. Ratings are independent for each eight-byte Room ROM
-- identity. A player is seeded lazily when their first rated match is committed.
CREATE TABLE IF NOT EXISTS elo_game_config (
	room_rom_id TEXT PRIMARY KEY CHECK(length(room_rom_id) = 8),
	enabled INTEGER NOT NULL DEFAULT 1 CHECK(enabled IN (0,1)),
	initial_rating INTEGER NOT NULL DEFAULT 1200 CHECK(initial_rating BETWEEN 100 AND 10000),
	k_factor INTEGER NOT NULL DEFAULT 32 CHECK(k_factor BETWEEN 1 AND 128),
	created_at INTEGER NOT NULL,
	updated_at INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS elo_ratings (
	room_rom_id TEXT NOT NULL CHECK(length(room_rom_id) = 8),
	user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
	rating INTEGER NOT NULL,
	peak_rating INTEGER NOT NULL,
	games INTEGER NOT NULL DEFAULT 0 CHECK(games >= 0),
	wins INTEGER NOT NULL DEFAULT 0 CHECK(wins >= 0),
	losses INTEGER NOT NULL DEFAULT 0 CHECK(losses >= 0),
	draws INTEGER NOT NULL DEFAULT 0 CHECK(draws >= 0),
	created_at INTEGER NOT NULL,
	updated_at INTEGER NOT NULL,
	PRIMARY KEY(room_rom_id,user_id)
);
CREATE INDEX IF NOT EXISTS elo_ratings_game_rating
	ON elo_ratings(room_rom_id,rating DESC,games DESC,user_id);
CREATE INDEX IF NOT EXISTS elo_ratings_user
	ON elo_ratings(user_id,updated_at DESC);

CREATE TABLE IF NOT EXISTS elo_matches (
	id INTEGER PRIMARY KEY AUTOINCREMENT,
	match_key BLOB NOT NULL UNIQUE CHECK(length(match_key) = 8),
	room_rom_id TEXT NOT NULL CHECK(length(room_rom_id) = 8),
	player1_user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE RESTRICT,
	player2_user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE RESTRICT,
	player1_result INTEGER NOT NULL CHECK(player1_result IN (0,1,2)),
	player1_before INTEGER NOT NULL,
	player2_before INTEGER NOT NULL,
	player1_after INTEGER NOT NULL,
	player2_after INTEGER NOT NULL,
	player1_delta INTEGER NOT NULL,
	player2_delta INTEGER NOT NULL,
	k_factor INTEGER NOT NULL,
	created_at INTEGER NOT NULL,
	CHECK(player1_user_id <> player2_user_id)
);
CREATE INDEX IF NOT EXISTS elo_matches_game_created
	ON elo_matches(room_rom_id,created_at DESC,id DESC);
CREATE INDEX IF NOT EXISTS elo_matches_player1
	ON elo_matches(player1_user_id,created_at DESC);
CREATE INDEX IF NOT EXISTS elo_matches_player2
	ON elo_matches(player2_user_id,created_at DESC);

-- Authenticated per-game high-score boards.  A board is independent of Elo and
-- may sort either high-to-low (points) or low-to-high (times/moves).  The exact
-- same score from the same user is stored once; another user may tie it.
CREATE TABLE IF NOT EXISTS highscore_boards (
	room_rom_id TEXT NOT NULL CHECK(length(room_rom_id) = 8),
	board_id INTEGER NOT NULL CHECK(board_id BETWEEN 0 AND 255),
	enabled INTEGER NOT NULL DEFAULT 1 CHECK(enabled IN (0,1)),
	sort_order TEXT NOT NULL DEFAULT 'high' CHECK(sort_order IN ('high','low')),
	name TEXT NOT NULL,
	unit TEXT NOT NULL DEFAULT '',
	created_at INTEGER NOT NULL,
	updated_at INTEGER NOT NULL,
	PRIMARY KEY(room_rom_id,board_id)
);

CREATE TABLE IF NOT EXISTS highscores (
	id INTEGER PRIMARY KEY AUTOINCREMENT,
	room_rom_id TEXT NOT NULL CHECK(length(room_rom_id) = 8),
	board_id INTEGER NOT NULL CHECK(board_id BETWEEN 0 AND 255),
	user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
	score INTEGER NOT NULL CHECK(score BETWEEN 0 AND 4294967295),
	created_at INTEGER NOT NULL,
	UNIQUE(room_rom_id,board_id,user_id,score),
	FOREIGN KEY(room_rom_id,board_id)
		REFERENCES highscore_boards(room_rom_id,board_id) ON DELETE CASCADE
);
CREATE INDEX IF NOT EXISTS highscores_board_score
	ON highscores(room_rom_id,board_id,score,created_at,id);
CREATE INDEX IF NOT EXISTS highscores_user
	ON highscores(user_id,created_at DESC,id DESC);

-- Only token digests are persisted; links expire after 30 minutes.
CREATE TABLE IF NOT EXISTS signup_email_tokens (
    token_hash TEXT PRIMARY KEY,
    email TEXT NOT NULL COLLATE NOCASE,
    expires_at INTEGER NOT NULL
);
CREATE INDEX IF NOT EXISTS signup_email_expiry ON signup_email_tokens(expires_at);

CREATE TABLE IF NOT EXISTS site_settings (key TEXT PRIMARY KEY, value TEXT NOT NULL);

CREATE TABLE IF NOT EXISTS directory_servers (
    origin TEXT PRIMARY KEY,
    server_id TEXT,
    manifest TEXT,
    checked_at INTEGER,
    succeeded_at INTEGER,
    error TEXT
);

CREATE TABLE IF NOT EXISTS development_certificates (
    user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
    slot INTEGER NOT NULL CHECK(slot BETWEEN 1 AND 4),
    device_id INTEGER NOT NULL UNIQUE REFERENCES device_codes(id) ON DELETE CASCADE,
    encrypted_bundle TEXT NOT NULL,
    PRIMARY KEY(user_id,slot)
);

CREATE TRIGGER IF NOT EXISTS development_certificate_revoke
AFTER UPDATE OF revoked_at ON device_codes WHEN NEW.revoked_at IS NOT NULL
BEGIN
    UPDATE development_certificates SET encrypted_bundle='' WHERE device_id=NEW.id;
END;

CREATE TABLE IF NOT EXISTS admin_messages (
 id INTEGER PRIMARY KEY, event_key TEXT NOT NULL, kind TEXT NOT NULL,
 title TEXT NOT NULL, body TEXT NOT NULL, created_at INTEGER NOT NULL,
 expires_at INTEGER, state TEXT NOT NULL DEFAULT 'open',
 decided_by INTEGER REFERENCES users(id), decided_at INTEGER
);
CREATE INDEX IF NOT EXISTS admin_messages_event ON admin_messages(event_key,state);
CREATE TABLE IF NOT EXISTS admin_message_reads (
 message_id INTEGER NOT NULL REFERENCES admin_messages(id) ON DELETE CASCADE,
 user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
 read_at INTEGER NOT NULL, PRIMARY KEY(message_id,user_id)
);

-- UzeNet Phone (VoIP/SIP) per-user BYO SIP credentials, admin-configured shared
-- trunk (e.g. VoIP.ms), daily shared-trunk quota accounting, and privacy-masked
-- call logs. SIP passwords are always stored authenticated+encrypted.
CREATE TABLE IF NOT EXISTS phone_sip_accounts (
	user_id INTEGER PRIMARY KEY REFERENCES users(id) ON DELETE CASCADE,
	provider_label TEXT NOT NULL DEFAULT '',
	sip_host TEXT NOT NULL,
	sip_port INTEGER NOT NULL DEFAULT 5060 CHECK(sip_port BETWEEN 1 AND 65535),
	sip_username TEXT NOT NULL,
	password_ciphertext TEXT NOT NULL,
	caller_id TEXT NOT NULL DEFAULT '',
	created_at INTEGER NOT NULL,
	updated_at INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS phone_shared_trunk (
	id INTEGER PRIMARY KEY CHECK(id = 1),
	enabled INTEGER NOT NULL DEFAULT 0 CHECK(enabled IN (0,1)),
	provider_label TEXT NOT NULL DEFAULT 'VoIP.ms',
	sip_host TEXT NOT NULL DEFAULT '',
	sip_port INTEGER NOT NULL DEFAULT 5060 CHECK(sip_port BETWEEN 1 AND 65535),
	sip_username TEXT NOT NULL DEFAULT '',
	password_ciphertext TEXT NOT NULL DEFAULT '',
	caller_id TEXT NOT NULL DEFAULT '',
	daily_limit_sec INTEGER NOT NULL DEFAULT 300 CHECK(daily_limit_sec BETWEEN 0 AND 86400),
	max_call_sec INTEGER NOT NULL DEFAULT 180 CHECK(max_call_sec BETWEEN 15 AND 3600),
	max_concurrent INTEGER NOT NULL DEFAULT 2 CHECK(max_concurrent BETWEEN 1 AND 32),
	allowed_prefixes TEXT NOT NULL DEFAULT '1',
	blocked_prefixes TEXT NOT NULL DEFAULT '911,1911,988,1988,411,1411,1900,1976,1809,1829,1849,1876,1658,1242,1246,1264,1268,1284,1345,1441,1473,1649,1664,1721,1758,1767,1784,1868,1869,1456,1500,1521,1522,1523,1524,1525,1526,1527,1528,1529,1533,1544,1566,1577,1588,1600,1622,1700,1710,1880,1881,1882,1670,1671,1684',
	updated_at INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS phone_daily_usage (
	user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
	usage_date TEXT NOT NULL,
	used_seconds INTEGER NOT NULL DEFAULT 0 CHECK(used_seconds >= 0),
	call_count INTEGER NOT NULL DEFAULT 0 CHECK(call_count >= 0),
	last_call_at INTEGER NOT NULL DEFAULT 0,
	PRIMARY KEY(user_id, usage_date)
);

CREATE INDEX IF NOT EXISTS phone_daily_usage_date
	ON phone_daily_usage(usage_date, used_seconds DESC);

CREATE TABLE IF NOT EXISTS phone_call_log (
	id INTEGER PRIMARY KEY AUTOINCREMENT,
	user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
	trunk_kind TEXT NOT NULL CHECK(trunk_kind IN ('shared','personal')),
	dialed_masked TEXT NOT NULL,
	status TEXT NOT NULL,
	duration_sec INTEGER NOT NULL DEFAULT 0 CHECK(duration_sec >= 0),
	started_at INTEGER NOT NULL,
	ended_at INTEGER NOT NULL
);

CREATE INDEX IF NOT EXISTS phone_call_log_started
	ON phone_call_log(started_at DESC);
