-- Separate from accounts.db: Room never needs account/password database access.
PRAGMA journal_mode=WAL;
CREATE TABLE IF NOT EXISTS support_sessions (
 code TEXT PRIMARY KEY CHECK(length(code)=8),
 user_id INTEGER NOT NULL, certificate TEXT NOT NULL CHECK(length(certificate)=64),
 tool_build INTEGER NOT NULL, firmware_build INTEGER NOT NULL,
 state TEXT NOT NULL CHECK(state IN ('waiting','claimed','closed','expired','disconnected')),
 created_at INTEGER NOT NULL, expires_at INTEGER NOT NULL, last_seen INTEGER NOT NULL,
 claimed_by INTEGER, closed_by INTEGER, event_count INTEGER NOT NULL DEFAULT 0,
 resumable INTEGER NOT NULL DEFAULT 0, generation INTEGER NOT NULL DEFAULT 0
);
CREATE UNIQUE INDEX IF NOT EXISTS support_one_device ON support_sessions(certificate)
 WHERE state IN ('waiting','claimed');
CREATE INDEX IF NOT EXISTS support_created ON support_sessions(created_at);
CREATE TABLE IF NOT EXISTS support_events (
 code TEXT NOT NULL REFERENCES support_sessions(code) ON DELETE CASCADE,
 seq INTEGER NOT NULL, received_at INTEGER NOT NULL, record BLOB NOT NULL CHECK(length(record)=8),
 PRIMARY KEY(code,seq)
);
CREATE TABLE IF NOT EXISTS support_audit (
 id INTEGER PRIMARY KEY, code TEXT NOT NULL, at INTEGER NOT NULL,
 actor INTEGER, event TEXT NOT NULL
);

CREATE TRIGGER IF NOT EXISTS support_state_audit AFTER UPDATE OF state ON support_sessions
WHEN OLD.state<>NEW.state BEGIN
 INSERT INTO support_audit(code,at,event) VALUES(NEW.code,CAST(strftime('%s','now') AS INTEGER),'state.'||NEW.state);
END;
