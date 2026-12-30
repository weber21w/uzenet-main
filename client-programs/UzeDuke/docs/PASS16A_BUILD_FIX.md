# Pass 16a — SerialLink strict-aliasing build fix

The direct-link state is intentionally overlaid on `Network_workspace.bytes` so
link and other network transports can share one SRAM arena.  AVR GCC sees a cast
from that byte array to `SerialLinkState *`; under strict aliasing it therefore
warns on every field access and may optimize the overlay incorrectly.

`SerialLinkState` now carries GCC's `may_alias` type attribute in addition to
`packed`.  This is a zero-runtime-cost annotation: no new buffer, copy, accessor,
or global `-fno-strict-aliasing` option is added.

The pass also corrects `NETWORK_WORKSPACE_SIZE`: it must remain 134 bytes even
with `WITH_LINK_CHAT=0`, because the stored input sideband is also used for
weapon pitch.  The previous 118-byte value was smaller than `SerialLinkState`
and intentionally tripped `SerialLinkStateFitsWorkspace`.
