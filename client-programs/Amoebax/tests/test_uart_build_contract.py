from pathlib import Path

root = Path(__file__).resolve().parents[1]
mk = (root / "default" / "Makefile").read_text()
uart = (root / "amoebax_uart.c").read_text()
main = (root / "main.c").read_text()

assert "-DUART=2" in mk
assert "-DUART_RX_BUFFER_SIZE=$(if $(filter 1,$(NET)),64,32)" in mk
assert "-DUART_TX_BUFFER_SIZE=8" in mk
assert "amoebax_uart.o" in mk
assert "AX_UartInit();" in main
assert "AX_UBRR_9600    372u" in uart
assert "AX_UBRR_115200   30u" in uart
print("amoebax UART build contract: OK")
