UART v4 source provenance
=========================
shared/un_minimal*.h/.S, un_uart_avr.h and un_wire.h originate in the
uzenet-main custom-firmware client/include directories. Bootstrap and ROM
identity helpers originate in uzenet-main/uzenet-uzebox-client.

network_uart.inc/.S and transport_uart.S adapt the SFA2 FIFO renderer's
constant-cycle UART slots. Contra adds the video-disabled dispatch slot.
Entry faults publish the fault phase; the serialized video/blank producer
releases PA7. This avoids racing the producer's flow-control decisions.
network.c owns the Contra-specific lockstep/session policy.

GPL-3.0-or-later, consistent with the surrounding Uzebox/SFA2 port code.
