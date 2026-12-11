uzenet_boot_client.c and .h are copied from the existing UzeNet project's
client-programs/UzenetRadio bootstrap helper (local snapshot 2026-10-27).
The game uses its saved-link, LINK_PING/PONG and ROM identification path, as
the current Fuji Battleships client does. The optional baud-change functions
are not used by Backgammon and are removed by the linker.

bg_net.c is Backgammon's bounded Room tunnel-8 protocol implementation.
It sends no Wi-Fi passwords or AT connection-setup commands. UNTool remains
responsible for the saved connection and identity. The normal sound mixer
services UART receive; the unused fifth audio channel is disabled to keep
32-column Mode 3 within its horizontal sync timing budget.

Protocol, server installation, recovery limits and test instructions are in
../server/PROTOCOL.md.
