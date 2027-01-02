/* Unit tests for the phone gateway's SIP digest builder and dial policy.
 * Includes the server source so its static helpers can be called directly. */
#define main phone_server_main
#include "../uzenet-phone-server.c"
#undef main

#include <assert.h>

static int failures = 0;

#define CHECK(cond, ...) do { \
    if (!(cond)) { fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__); \
                   fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); failures++; } \
} while (0)

/* A carrier challenge with long realm/nonce/opaque values must never make
 * build_digest_header write past its buffer. Sweep the realm length so the
 * base header lands at every distance from the end of the buffer, which is
 * where the old `n += snprintf(...)` arithmetic wrapped. */
static void test_digest_header_is_bounded(void) {
    enum { CAP = 640, GUARD = 512 };
    char user[65], host[121], uri[256], nonce[160], opaque[128], realm[128];
    char chal[1024];
    memset(user, 'u', 64); user[64] = '\0';
    memset(host, 'h', 120); host[120] = '\0';
    memset(nonce, 'N', 159); nonce[159] = '\0';
    memset(opaque, 'O', 40); opaque[40] = '\0';
    snprintf(uri, sizeof(uri), "sip:12125550100@%s:5060", host);

    int fitted = 0, refused = 0;
    for (int rl = 1; rl < 128; ++rl) {
        memset(realm, 'R', (size_t)rl); realm[rl] = '\0';
        snprintf(chal, sizeof(chal),
                 "Digest realm=\"%s\", nonce=\"%s\", qop=\"auth\", opaque=\"%s\", algorithm=MD5",
                 realm, nonce, opaque);
        char *buf = malloc(CAP + GUARD);
        memset(buf, 'Z', CAP + GUARD);
        bool ok = build_digest_header(chal, "INVITE", uri, user, "pw", false, buf, CAP);
        for (int i = CAP; i < CAP + GUARD; ++i) {
            if (buf[i] != 'Z') {
                CHECK(0, "realm_len=%d: byte %d past the %d-byte buffer was overwritten", rl, i, CAP);
                break;
            }
        }
        if (ok) {
            size_t len = strnlen(buf, CAP);
            CHECK(len < CAP, "realm_len=%d: header not terminated inside buffer", rl);
            CHECK(len >= 2 && strcmp(buf + len - 2, "\r\n") == 0, "realm_len=%d: header lacks CRLF", rl);
            CHECK(strstr(buf, "opaque=\"") != NULL, "realm_len=%d: header lost opaque", rl);
            fitted++;
        } else {
            CHECK(buf[0] == '\0', "realm_len=%d: refused header left partial text", rl);
            refused++;
        }
        free(buf);
    }
    CHECK(fitted > 0 && refused > 0, "sweep should cover both outcomes (fitted=%d refused=%d)", fitted, refused);

    /* A normal challenge still produces a complete header. */
    char out[640];
    bool ok = build_digest_header("Digest realm=\"mock.voip.ms\", nonce=\"abc\", qop=\"auth\"",
                                  "BYE", "sip:13125550199@127.0.0.1:5060", "100001", "pw",
                                  true, out, sizeof(out));
    CHECK(ok && strncmp(out, "Proxy-Authorization: Digest username=\"100001\"", 45) == 0,
          "normal challenge: %s", out);
}

static uint8_t dial(const phone_trunk_t *trunk, const char *number, char out[PHN_MAX_DIGITS + 2]) {
    memset(out, 0, PHN_MAX_DIGITS + 2);
    return normalize_and_validate_number(number, strlen(number), trunk, out);
}

static void expect(const phone_trunk_t *trunk, const char *number, uint8_t want, const char *why) {
    char out[PHN_MAX_DIGITS + 2];
    uint8_t got = dial(trunk, number, out);
    CHECK(got == want, "%s: dialing %s gave reason %u, want %u", why, number, got, want);
}

static void test_shared_trunk_policy(void) {
    phone_trunk_t shared;
    memset(&shared, 0, sizeof(shared));
    shared.trunk_kind = PHN_TRUNK_SHARED;

    /* Admin cleared both lists: must still be NANP-only with the built-in floor. */
    const char *always_blocked[] = {
        "12645551234",      /* Anguilla */
        "16585551234",      /* Jamaica overlay */
        "17215551234",      /* Sint Maarten */
        "18765551234",      /* Jamaica */
        "18095551234",      /* Dominican Republic */
        "+1 (900) 555-1234",/* premium 900 */
        "12129761234",      /* 976 premium exchange under area code 212 */
        "2129761234",       /* same, 10-digit form */
        "011442071234567",  /* international */
        "442071234567",     /* international without exit code */
        "8825551234567",    /* international networks */
        NULL,
    };
    for (int i = 0; always_blocked[i]; ++i)
        expect(&shared, always_blocked[i], PHN_RSN_NUMBER_BLOCKED, "empty lists");

    expect(&shared, "2125550123", PHN_RSN_OK, "empty lists, US number");
    expect(&shared, "17875551234", PHN_RSN_OK, "empty lists, Puerto Rico (domestic)");
    expect(&shared, "14165551234", PHN_RSN_OK, "empty lists, Toronto");

    /* An admin allow list that opens international calling still keeps the floor. */
    snprintf(shared.allowed_prefixes, sizeof(shared.allowed_prefixes), "1,44");
    expect(&shared, "011442071234567", PHN_RSN_NUMBER_BLOCKED, "allow 1,44 (011 form not listed)");
    expect(&shared, "442071234567", PHN_RSN_OK, "allow 1,44");
    expect(&shared, "18765551234", PHN_RSN_NUMBER_BLOCKED, "allow 1,44, Jamaica");
    expect(&shared, "12129761234", PHN_RSN_NUMBER_BLOCKED, "allow 1,44, 976 exchange");

    /* BYO (personal) SIP accounts pay their own bills: only emergency rules apply. */
    phone_trunk_t personal;
    memset(&personal, 0, sizeof(personal));
    personal.trunk_kind = PHN_TRUNK_PERSONAL;
    expect(&personal, "18765551234", PHN_RSN_OK, "personal, Jamaica");
    expect(&personal, "442071234567", PHN_RSN_OK, "personal, UK");
    expect(&personal, "911", PHN_RSN_NUMBER_BLOCKED, "personal, emergency");
}

/* Paid or non-geographic NANP numbers that look like ordinary 1-NPA-NXX-XXXX
 * calls. Before the floor covered them, 18 of these 20 got through. */
static void test_shared_trunk_paid_and_nongeographic(void) {
    phone_trunk_t shared;
    memset(&shared, 0, sizeof(shared));
    shared.trunk_kind = PHN_TRUNK_SHARED;   /* empty lists: the floor alone */
    static const char *const blocked[] = {
        "15005551234",  /* 500 personal numbers */
        "15215551234", "15295551234",       /* 52x */
        "15335551234", "15445551234", "15665551234", "15775551234", "15885551234",
        "17005551234",  /* 700 carrier services */
        "17105551234",  /* 710 US government */
        "16005551234", "16225551234",       /* Canadian non-geographic */
        "18805551234", "18815551234", "18825551234",  /* paid toll-free */
        "14565551234",  /* inbound international */
        "13125551212", "3125551212",        /* NPA-555-1212 directory assistance */
        "12905551234", "13725551234", "19655551234",  /* reserved N9X / 37X / 96X */
        "19005551234", "12129761234", "18765551234",  /* still: 900, 976, Jamaica */
    };
    for (size_t i = 0; i < sizeof(blocked) / sizeof(blocked[0]); ++i) {
        expect(&shared, blocked[i], PHN_RSN_NUMBER_BLOCKED, "floor, paid/non-geographic");
    }
    static const char *const allowed[] = {
        "13125550199", "3125550199",   /* Chicago */
        "18005551234", "18885551234",  /* free toll-free */
        "17875551234",                 /* Puerto Rico */
        "13405551234",                 /* USVI */
        "16715551234",                 /* Guam: only the admin default list blocks it */
        "14165551234", "16045551234",  /* Toronto, Vancouver */
        "13125555555",                 /* 555 exchange, not 1212 */
    };
    for (size_t i = 0; i < sizeof(allowed) / sizeof(allowed[0]); ++i) {
        expect(&shared, allowed[i], PHN_RSN_OK, "floor, ordinary US/Canada");
    }
    /* A personal trunk is the user's own bill: none of this applies. */
    phone_trunk_t personal;
    memset(&personal, 0, sizeof(personal));
    personal.trunk_kind = PHN_TRUNK_PERSONAL;
    expect(&personal, "15005551234", PHN_RSN_OK, "personal, 500");
    expect(&personal, "13125551212", PHN_RSN_OK, "personal, 555-1212");
}

static void test_caller_id_uri_user(void) {
    static const struct { const char *cid, *fallback, *want; } cases[] = {
        {"+1 (404) 555-0100", "acct", "+14045550100"},
        {"14045550100", "acct", "14045550100"},
        {" 404.555.0100 ", "acct", "4045550100"},
        {"", "100001_main", "100001_main"},
        {"+", "acct", "acct"},
        {"Uzebox Phone", "acct", "acct"},
        {"+1 (404) <sip:evil>;tag=x", "acct", "+1404"},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        char out[68];
        sip_user_from_caller_id(cases[i].cid, cases[i].fallback, out, sizeof(out));
        CHECK(strcmp(out, cases[i].want) == 0, "caller ID '%s' -> '%s', want '%s'",
              cases[i].cid, out, cases[i].want);
    }
}

static void test_public_ipv4(void) {
    static const struct { const char *ip; bool pub; } cases[] = {
        {"127.0.0.1", false}, {"127.1.2.3", false}, {"10.1.2.3", false}, {"172.16.0.1", false},
        {"172.31.255.255", false}, {"192.168.1.1", false}, {"169.254.169.254", false},
        {"100.64.0.1", false}, {"0.0.0.0", false}, {"224.0.0.1", false}, {"255.255.255.255", false},
        {"192.0.2.10", false}, {"198.51.100.1", false}, {"203.0.113.9", false}, {"198.18.0.1", false},
        {"8.8.8.8", true}, {"172.32.0.1", true}, {"208.100.60.10", true}, {"100.128.0.1", true},
        {"192.169.0.1", true},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        struct in_addr a;
        inet_pton(AF_INET, cases[i].ip, &a);
        CHECK(is_public_ipv4(a) == cases[i].pub, "%s: public=%d, want %d",
              cases[i].ip, is_public_ipv4(a), cases[i].pub);
    }
}

static void test_dialog_matching(void) {
    phone_call_t c;
    memset(&c, 0, sizeof(c));
    snprintf(c.call_id, sizeof(c.call_id), "abc123@uzenet");
    snprintf(c.from_tag, sizeof(c.from_tag), "ourtag");
    const char *good_resp =
        "SIP/2.0 200 OK\r\nVia: SIP/2.0/UDP 1.2.3.4\r\n"
        "From: <sip:+14045550100@sip.example>;tag=ourtag\r\nTo: <sip:1312@sip.example>;tag=far\r\n"
        "Call-ID: abc123@uzenet\r\nCSeq: 1 INVITE\r\n\r\n";
    const char *compact_resp =
        "SIP/2.0 180 Ringing\r\nv: SIP/2.0/UDP 1.2.3.4\r\n"
        "f: <sip:x@y>;tag=ourtag\r\nt: <sip:1312@y>;tag=far\r\ni: abc123@uzenet\r\nCSeq: 1 INVITE\r\n\r\n";
    const char *wrong_cid =
        "SIP/2.0 200 OK\r\nFrom: <sip:x@y>;tag=ourtag\r\nCall-ID: abc123@evil\r\nCSeq: 1 INVITE\r\n\r\n";
    const char *wrong_tag =
        "SIP/2.0 200 OK\r\nFrom: <sip:x@y>;tag=other\r\nCall-ID: abc123@uzenet\r\nCSeq: 1 INVITE\r\n\r\n";
    const char *no_cid = "SIP/2.0 200 OK\r\nFrom: <sip:x@y>;tag=ourtag\r\nCSeq: 1 INVITE\r\n\r\n";
    CHECK(sip_response_is_ours(&c, good_resp), "matching response rejected");
    CHECK(sip_response_is_ours(&c, compact_resp), "compact-form response rejected");
    CHECK(!sip_response_is_ours(&c, wrong_cid), "response with another Call-ID accepted");
    CHECK(!sip_response_is_ours(&c, wrong_tag), "response with another From tag accepted");
    CHECK(!sip_response_is_ours(&c, no_cid), "response without Call-ID accepted");

    const char *bye_ok =
        "BYE sip:gw@5.6.7.8 SIP/2.0\r\nFrom: <sip:1312@y>;tag=far\r\nTo: <sip:x@y>;tag=ourtag\r\n"
        "Call-ID: abc123@uzenet\r\nCSeq: 2 BYE\r\n\r\n";
    const char *bye_no_to_tag =
        "BYE sip:gw@5.6.7.8 SIP/2.0\r\nFrom: <sip:1312@y>;tag=far\r\nTo: <sip:x@y>\r\n"
        "Call-ID: abc123@uzenet\r\nCSeq: 2 BYE\r\n\r\n";
    const char *bye_junk = "BYE sip:x@evil SIP/2.0\r\nCall-ID: junk\r\nCSeq: 9 BYE\r\n\r\n";
    CHECK(sip_request_in_dialog(&c, bye_ok), "in-dialog BYE rejected (remote tag not learned yet)");
    snprintf(c.to_tag, sizeof(c.to_tag), "far");
    CHECK(sip_request_in_dialog(&c, bye_ok), "in-dialog BYE rejected");
    snprintf(c.to_tag, sizeof(c.to_tag), "someoneelse");
    CHECK(!sip_request_in_dialog(&c, bye_ok), "BYE from another remote tag accepted");
    snprintf(c.to_tag, sizeof(c.to_tag), "far");
    CHECK(!sip_request_in_dialog(&c, bye_no_to_tag), "BYE without our tag accepted");
    CHECK(!sip_request_in_dialog(&c, bye_junk), "junk BYE accepted");

    char v[64];
    CHECK(extract_sip_header(compact_resp, "Call-ID", v, sizeof(v)) && strcmp(v, "abc123@uzenet") == 0,
          "compact i: not read as Call-ID");
    CHECK(!extract_sip_header("SIP/2.0 200 OK\r\nFoo: bar\r\n\r\n", "From", v, sizeof(v)),
          "'Foo:' read as compact From");
}

static void test_idle_check(void) {
    CHECK(!console_went_quiet(10000, 10005, 25), "a packet stamped just after 'now' looked like 25 s of silence");
    CHECK(!console_went_quiet(10000, 10000, 25), "same-instant packet looked idle");
    CHECK(!console_went_quiet(35000, 10000, 25), "exactly 25 s is not yet idle");
    CHECK(console_went_quiet(35001, 10000, 25), "25.001 s of silence not detected");
    CHECK(!console_went_quiet(99999999, 0, 0), "idle check disabled with 0 still fired");
}

static int64_t q_int(sqlite3 *db, const char *sql) {
    sqlite3_stmt *st = NULL;
    int64_t v = -1;
    if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK && sqlite3_step(st) == SQLITE_ROW) {
        v = sqlite3_column_int64(st, 0);
    }
    sqlite3_finalize(st);
    return v;
}

/* Checkpointing a call several times bills each second once and keeps one log row. */
static void test_usage_checkpoints(void) {
    sqlite3 *db = NULL;
    CHECK(sqlite3_open(":memory:", &db) == SQLITE_OK, "open in-memory db");
    CHECK(sqlite3_exec(db,
        "CREATE TABLE phone_daily_usage(user_id INTEGER, usage_date TEXT, used_seconds INTEGER NOT NULL DEFAULT 0 "
        "CHECK(used_seconds >= 0), call_count INTEGER NOT NULL DEFAULT 0, last_call_at INTEGER NOT NULL DEFAULT 0, "
        "PRIMARY KEY(user_id, usage_date));"
        "CREATE TABLE phone_call_log(id INTEGER PRIMARY KEY AUTOINCREMENT, user_id INTEGER, trunk_kind TEXT, "
        "dialed_masked TEXT, status TEXT, duration_sec INTEGER CHECK(duration_sec >= 0), started_at INTEGER, "
        "ended_at INTEGER);", NULL, NULL, NULL) == SQLITE_OK, "create tables");
    int64_t row = 0;
    uint32_t billed = 0;
    CHECK(write_call_usage(db, 7, PHN_TRUNK_SHARED, "13125550199", "active", 0, 100, 100, &row, &billed),
          "write at answer");
    CHECK(write_call_usage(db, 7, PHN_TRUNK_SHARED, "13125550199", "active", 15, 100, 115, &row, &billed),
          "checkpoint 15 s");
    CHECK(write_call_usage(db, 7, PHN_TRUNK_SHARED, "13125550199", "active", 30, 100, 130, &row, &billed),
          "checkpoint 30 s");
    CHECK(write_call_usage(db, 7, PHN_TRUNK_SHARED, "13125550199", "completed", 37, 100, 137, &row, &billed),
          "final 37 s");
    CHECK(q_int(db, "SELECT SUM(used_seconds) FROM phone_daily_usage WHERE user_id=7") == 37,
          "used_seconds=%lld, want 37", (long long)q_int(db, "SELECT SUM(used_seconds) FROM phone_daily_usage"));
    CHECK(q_int(db, "SELECT SUM(call_count) FROM phone_daily_usage WHERE user_id=7") == 1, "call_count != 1");
    CHECK(q_int(db, "SELECT COUNT(*) FROM phone_call_log") == 1, "more than one log row");
    CHECK(q_int(db, "SELECT duration_sec FROM phone_call_log") == 37, "log duration != 37");
    CHECK(q_int(db, "SELECT status='completed' FROM phone_call_log") == 1, "log status not final");
    CHECK(billed == 37 && row > 0, "billed=%u row=%lld", billed, (long long)row);

    /* A refused write bills nothing, and the next checkpoint catches up. */
    sqlite3_exec(db, "CREATE TRIGGER no_log BEFORE UPDATE ON phone_call_log BEGIN SELECT RAISE(ABORT,'locked'); END;",
                 NULL, NULL, NULL);
    int64_t row2 = 0;
    uint32_t billed2 = 0;
    CHECK(write_call_usage(db, 8, PHN_TRUNK_SHARED, "13125550199", "active", 0, 200, 200, &row2, &billed2),
          "second call: write at answer");
    CHECK(!write_call_usage(db, 8, PHN_TRUNK_SHARED, "13125550199", "active", 15, 200, 215, &row2, &billed2),
          "a failing write reported success");
    CHECK(billed2 == 0 && q_int(db, "SELECT used_seconds FROM phone_daily_usage WHERE user_id=8") == 0,
          "a failed write was half-applied (billed=%u)", billed2);
    sqlite3_exec(db, "DROP TRIGGER no_log", NULL, NULL, NULL);
    CHECK(write_call_usage(db, 8, PHN_TRUNK_SHARED, "13125550199", "active", 30, 200, 230, &row2, &billed2),
          "retry after failure");
    CHECK(q_int(db, "SELECT used_seconds FROM phone_daily_usage WHERE user_id=8") == 30, "retry did not catch up");

    /* Personal trunks keep a call log but never touch the shared quota. */
    int64_t row3 = 0;
    uint32_t billed3 = 0;
    CHECK(write_call_usage(db, 9, PHN_TRUNK_PERSONAL, "442071234567", "completed", 50, 300, 350, &row3, &billed3),
          "personal write");
    CHECK(q_int(db, "SELECT COUNT(*) FROM phone_daily_usage WHERE user_id=9") == 0, "personal call billed to quota");
    CHECK(q_int(db, "SELECT COUNT(*) FROM phone_call_log WHERE user_id=9 AND trunk_kind='personal'") == 1,
          "personal call not logged");
    sqlite3_close(db);
}

int main(void) {
    test_digest_header_is_bounded();
    test_shared_trunk_policy();
    test_shared_trunk_paid_and_nongeographic();
    test_caller_id_uri_user();
    test_public_ipv4();
    test_dialog_matching();
    test_usage_checkpoints();
    test_idle_check();
    if (failures) {
        fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    puts("PASS: digest header stays inside its buffer; shared trunk dial policy fails closed "
         "(incl. paid/non-geographic NANP); caller ID, public-address and dialog checks; usage checkpoints; idle check");
    return 0;
}
