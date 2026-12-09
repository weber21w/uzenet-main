PRAGMA foreign_keys = ON;
PRAGMA journal_mode = WAL;

CREATE TABLE IF NOT EXISTS schema_meta (
	key TEXT PRIMARY KEY,
	value TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS users (
	id INTEGER PRIMARY KEY AUTOINCREMENT CHECK(id > 0 AND id < 65535),
	-- Retained nullable for forward compatibility; registration currently
	-- collects no email address and never sends email.
	email TEXT COLLATE NOCASE UNIQUE,
	display_name TEXT NOT NULL COLLATE NOCASE UNIQUE,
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

CREATE TABLE IF NOT EXISTS account_recovery_codes (
	user_id INTEGER PRIMARY KEY REFERENCES users(id) ON DELETE CASCADE,
	code_hash TEXT NOT NULL UNIQUE,
	created_at INTEGER NOT NULL
);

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
