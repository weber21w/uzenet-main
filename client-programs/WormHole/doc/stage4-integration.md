# Stage-4 Uzebox integration notes

## Required sources

In the current normal Uzebox layout these files all live directly in the project root. The original Stage-4 list was:

```text
uzenet_boot_client.c
uzenet_uzebox_platform.c
uzenet_wormhole_transport.c
uzenet_wormhole_client.c
```

Enable UART and the enlarged true-random pool in the kernel configuration.

## Random callback

The high-level API deliberately takes a callback so the application owns the
entropy stream. A typical adapter around `uw_entropy_stream` is:

```c
static int worm_random(void *ctx, uint8_t *out, size_t n)
{
    uw_entropy_stream *s = (uw_entropy_stream *)ctx;
    uw_entropy_read(s, out, n);
    return 1;
}
```

Seed the stream once from all 32 bytes exposed by the patched kernel startup
collector. Do not repeatedly seed it from `GetTrueRandomSeed()`; that API
returns the same startup seed on every call.

## Buffers

For the rendezvous phase:

```c
static UzeWormholeClient worm;
static uint8_t json[UZE_WORM_CLIENT_JSON_BYTES];   /* 768 */
static uint8_t body[UZE_WORM_CLIENT_BODY_BYTES];   /* 320 */
```

The application output may alias `body`:

```c
size_t app_len;
int hs_result;

r = UzeWormholeClientPoll(&worm,
                          json, sizeof(json),
                          body, sizeof(body),
                          body, sizeof(body), &app_len,
                          &hs_result, timeout_frames);
```

Consume an `UW_HS_RESULT_APP` payload before the next poll overwrites `body`.

## Allocate/send-side start

```c
r = UzeWormholeClientStartAllocate(&worm,
                                    worm_random, &rng,
                                    json, sizeof(json),
                                    120, 900, 300);
```

Poll until `worm.hs.code` becomes non-empty after the `allocated` response. Show
that code to the user. Continue polling until `UW_HS_RESULT_VERIFIED`.

## Join/receive-side start

After the user enters a complete code:

```c
r = UzeWormholeClientStartJoin(&worm, code,
                                worm_random, &rng,
                                json, sizeof(json),
                                120, 900, 300);
```

The entered code may be a normal desktop word code or a compact Stage-4 hex-tail
code.

## Closing

Use a normal Wormhole mood string such as `"happy"` after successful completion
or an error mood on failure, then call:

```c
UzeWormholeClientClose(&worm, "happy", json, sizeof(json), 180);
```

This sends rendezvous `release`/`close`, closes the WebSocket and temporary SSL
socket, restores the previous SNI and resets the ESP so its saved UzeNet link
can reconnect.

## Stage-5 handoff

The first numeric encrypted application records will contain the
`text-or-file-xfer` offer/answer and Transit hints. File bytes should not travel
through the mailbox. Stage 5 will connect to the Transit relay and stream SD
sectors through SecretBox/Transit framing using small fixed buffers.
