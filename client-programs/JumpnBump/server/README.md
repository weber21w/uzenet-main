# Historical Room profile patch

This directory describes the obsolete preliminary fixed-slot integration.
Build 75 uses the native arena module and the current portable endpoint instead;
see `../../../uzenet-jnb-arena/README.md`. Do not apply the historical patch to
implement current arena play.

# UzeNet Room companion change

`uzenet-room_jumpnbump_profile.patch` is based on the Room source paired with
the current MegaBomber fixed-slot client.

It adds `JUMPNBMP` to the same fixed-four-slot/one-byte host profile, but marks
that game profile as **no late join** for now. MegaBomber retains late join.
This is necessary because MegaBomber has explicit inter-match `ALLOW_JOIN`
barriers, while the current Jump'n Bump recovery build does not yet have round
flow where membership can safely change.

Jump'n Bump's probe requires at least two network humans before Room starts the
match; unused seats remain deterministic bots. No generic wire command numbers
or MegaBomber behavior are changed.

`test_jumpnbump_profile_e2e.py` is the paired Room end-to-end fixed-slot test
adapted to the `JUMPNBMP` identity. Place/run it from `uzenet-room/` after
applying the patch; it uses the existing Room test helpers.

Validation performed for this checkpoint:

- patched `uzenet-room-server` compiled with GCC/OpenSSL;
- the full existing Room `make test` suite passed;
- the Jump'n Bump identity variant of the fixed-slot STATE/PAD/FRAME end-to-end
  test passed.
