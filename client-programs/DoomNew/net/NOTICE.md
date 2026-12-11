The UART blanking service and fixed-cycle UART macros are adapted from the
local SFA2 project's fifo_display/network_uart.S and network_uart.inc.
The AVR client is built from the sibling uzenet-master/custom-firmware tree;
it is not duplicated here. Existing upstream notices and licenses apply.

tools/doom_emulator_api.py and tools/doom_network_peer_fixture.c are adapted
from SFA2's emulator API and ESP endpoint test fixture. The fixture supplies
an in-process peer transport and is never included in the game ROM.
