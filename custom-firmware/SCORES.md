# Asynchronous high scores (UART v4)

`UE_SCORES` / `UM_SCORES` is appended as opcode 42 (`0x2a`). All older
opcodes and legacy tunnel-7 packets retain their values. A firmware without
this extension returns the normal unknown-command error; clients should
disable online scores and continue local play.

The ESP owns four jobs and a cached top eight. The AVR does not parse TLS,
keep a leaderboard during gameplay, or wait for the database transaction.
An accepted UART job is **queued**, not proof of persistence. Poll STATUS
to confirm a submission; only OK or DUPLICATE confirms database success.

All UART integers below are little endian. Commands are the arguments to
UM_SCORES, excluding the normal UART type/tag/opcode envelope.

| Command | Request | Successful response payload |
|---|---|---|
| Capabilities | empty | version=1, rows=8, name bytes=13, jobs=4 |
| OPEN | `01 rom[8]` | state |
| SUBMIT | `02 board score:u32 [rom[8]]` | PENDING, job:u32 |
| TOP | `03 board count:1..8 [rom[8]]` | PENDING, query:u32 |
| READ | `04 [query:u32] index` | state, count, index, rank, score:u32, name length, name |
| STATUS | `05 [job:u32]` | state, board, score:u32, rank:u16 |

`SUBMIT` and `TOP` optionally accept an inline trailing `rom[8]` (lengths 14
and 11 respectively) to bind the ROM atomically in the same frame with no
separate `OPEN` command. `STATUS` with no ID (`05`) or `job == 0` queries the
most recent job; `READ` with no ID (`04 index`) or `query == 0` reads the most
recent `TOP` snapshot.

ORing `USCORE_WAIT` (`0x20`) onto `SUBMIT` (`0x22`) or `TOP` (`0x23`) instructs
the endpoint to hold the UART reply internally (retrying saved-link TLS
bring-up for up to 15 s if needed) until the server responds or times out:
- `USCORE_WAIT | USCORE_SUBMIT` returns the final `STATUS` payload directly
  (`state, board, score:u32, rank:u16`).
- `USCORE_WAIT | USCORE_TOP` returns `READ` row 0 directly (including total
  `count` and display-formatted name, or `EMPTY` if the board has zero rows);
  subsequent rows `1..count-1` can be read immediately with 2-byte `04 index`.

Non-success commands may return a single state byte. READ with an empty
successful snapshot returns EMPTY,count=0,index. Never read subsequent fields
without checking length and state.

For AVR programs with eight-byte request storage, OPEN can be sent in three
atomic staging packets: `40 rom[0..2]`, `43 rom[3..5]`, `46 rom[6..7]`.
The active ROM changes only after the complete validated sequence. Compact
submission is `(80|board) score:u24`, supporting boards 0..127. Full SUBMIT
supports all 256 boards and 32 score bits. START also binds its ROM for scores.

States: OK=0, DUPLICATE=1, DISABLED=2, INVALID=3, ERROR=4, BUSY=5,
PENDING=6, EMPTY=7, UNSUPPORTED=8, TIMEOUT=9. Queue overflow is explicit;
there is no unbounded retry or durable offline queue. Active jobs expire in
six seconds, queued jobs in fifteen seconds. IDs never wrap and stale IDs
cannot read a newer snapshot. Changing OPEN affects future jobs only.
Identical pending submissions coalesce; database duplicates are idempotent.
READ applies the existing NAME_FORMAT/NAME_MAP character transformation.

## TLS and score service

The existing authenticated transparent TLS connection carries a 19-byte
control request: `78 kind id:LE32 rom[8] board value:LE32`; kind 1 submits,
kind 2 queries TOP. It works before and during a UDP gameplay lease.
Replies are `UNCS length:u8 body[length]` and are filtered inside the ESP,
alongside UNCT/UNCP/UNCX. Score replies do not consume pending ticket replies.
The AVR only receives responses to explicit UART commands.

Submit body: `id:LE32 90 state board score:BE32 rank:BE16`.
TOP body: `id:LE32 91 state board count`, followed by records
`rank:BE16 score:BE32 name-length name[0..13]`. Tied scores share rank.

Room derives UID from the client certificate, requires room.use to connect,
and requires scores.submit for writes. Authenticated reads need no write
permission. It generates a fresh random eight-byte correlation token and
forwards tunnel-7 sidecar opcodes 52/53 (hex), with responses 92/93. Each
request contains token[8], ROM[8], board, then score:BE32 or count. Responses
contain token[8], state, board, then the score/rank or count/records above.
Tokens bind UID, connection, kind and board for five seconds. Only the owning
TLS thread writes replies. CLOSE cancels pending reply routing before UNCX;
reused connection slots are cleared. Legacy score and Elo formats are unchanged.

Servers must update Room and uzenet-score together. This extension does not
provide score verification or anti-cheat: an authenticated client still
supplies its own score.
