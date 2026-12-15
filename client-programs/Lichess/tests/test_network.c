#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <avr/io.h>

#include "../Network.h"
#include "host_include/uzebox.h"

volatile uint8_t UBRR0H, UBRR0L, UCSR0A, UCSR0B, UCSR0C;
volatile uint8_t DDRA, DDRD, PORTA, PORTD;
static uint8_t rx[256], tx[4096], received[64];
static unsigned rx_len, rx_pos, tx_len, tx_limit = sizeof(tx), deliveries;
static uint8_t received_tunnel, received_len;

void InitUartRxBuffer(void) { rx_len = rx_pos = 0; }
void InitUartTxBuffer(void) { tx_len = 0; }
uint8_t IsUartTxBufferFull(void) { return tx_len >= tx_limit; }
int8_t UartSendChar(uint8_t byte) { assert(tx_len < sizeof(tx)); tx[tx_len++] = byte; return 0; }
uint8_t UartUnreadCount(void) { return (uint8_t)(rx_len - rx_pos); }
int16_t UartReadChar(void) { return rx_pos < rx_len ? rx[rx_pos++] : -1; }
uint8_t GetVsyncFlag(void) { return 1; }
void ClearVsyncFlag(void) {}
void Uzenet_OnTunnelFrame(uint8_t tunnel, const uint8_t *data, uint8_t length) {
	assert(length <= sizeof(received));
	received_tunnel = tunnel;
	received_len = length;
	memcpy(received, data, length);
	++deliveries;
}

static void feed(const uint8_t *bytes, unsigned length) {
	/* UART interrupts may divide an incoming record at every byte. */
	while (length--) {
		rx[0] = *bytes++;
		rx_pos = 0;
		rx_len = 1;
		Uzenet_Update();
	}
}

static void tick(void) { Uzenet_FrameTick(); Uzenet_Update(); }

static void connect_saved_link(void) {
	static const uint8_t probe[] = {0x20, 'U','Z','C','H','E','S','S','1', 0x26,0,0,0x35,0};
	static const uint8_t rsvp[] = {0x36,0,0,0,0,0,0,0,0,0};
	DDRA = PORTA = (1 << PA7) | (1 << PA6);
	DDRD = PORTD = (1 << PD3);
	Uzenet_Init();
	assert(!(DDRA & (1 << PA7)) && !(PORTA & (1 << PA7)));
	assert(!(DDRD & (1 << PD3)) && !(PORTD & (1 << PD3)));
	assert((DDRA & (1 << PA6)) && (PORTA & (1 << PA6)));
	assert(UBRR0H == 1 && UBRR0L == 0x74);
	assert(uzenet_step == UN_STEP_WAIT_LINK);
	tick();
	assert(tx_len == 1 && tx[0] == 0x37);
	feed((const uint8_t *)"!M\0\0", 4);
	assert(!Uzenet_IsReady());
	feed((const uint8_t *)"\x38", 1);
	tick();
	assert(tx_len == 1 + sizeof(probe));
	assert(memcmp(tx + 1, probe, sizeof(probe)) == 0);
	assert(!Uzenet_IsReady());
	feed(rsvp, sizeof(rsvp));
	assert(Uzenet_IsReady());
}

int main(void) {
	static const uint8_t hello[] = {0xF6,4,0x81,1,0,0};
	static const uint8_t move[] = {0x03,12,28,0};
	connect_saved_link();
	feed(hello, sizeof(hello));
	assert(deliveries == 1 && received_tunnel == 6 && received_len == 4);
	assert(received[0] == 0x81);

	unsigned start = tx_len;
	tx_limit = tx_len + 2;
	assert(Uzenet_TrySendTunnel(6, move, sizeof(move)));
	Uzenet_Update();
	assert(!Uzenet_TxIdle());
	assert(!Uzenet_TrySendTunnel(6, move, sizeof(move)));
	tx_limit = sizeof(tx);
	Uzenet_Update();
	assert(Uzenet_TxIdle() && tx_len == start + 6);
	assert(tx[start] == 0xF6 && tx[start+1] == 4);
	assert(memcmp(tx + start + 2, move, sizeof(move)) == 0);
	assert(!Uzenet_TrySendTunnel(6, move, 255));
	assert(!Uzenet_TrySendTunnel(6, move, 254));
	assert(!Uzenet_TrySendTunnel(16, move, sizeof(move)));

	/* A large unrelated frame is drained without truncating a Lichess frame. */
	uint8_t large[257] = {0xF1,255};
	memset(large + 2, 0xF6, 255);
	feed(large, sizeof(large));
	assert(deliveries == 1 && Uzenet_IsReady());
	feed(hello, sizeof(hello));
	assert(deliveries == 2);
	large[0] = 0xF6;
	feed(large, sizeof(large));
	assert(uzenet_step == UN_STEP_ERROR && uzenet_error == UN_ERROR_RX_OVERFLOW);

	connect_saved_link();
	start = tx_len;
	for (unsigned i = 0; i < 300; ++i) tick();
	assert(tx_len == start + 1 && tx[tx_len-1] == 0x37);
	feed((const uint8_t *)"\x38", 1);
	for (unsigned i = 0; i < 900; ++i) tick();
	assert(Uzenet_IsReady());
	tick();
	assert(uzenet_step == UN_STEP_ERROR && uzenet_error == UN_ERROR_NO_LINK);
	Uzenet_Retry();
	tick();
	assert(tx_len == 1 && tx[0] == 0x37);
	for (unsigned i = 0; i < 1801; ++i) tick();
	assert(uzenet_step == UN_STEP_ERROR && uzenet_error == UN_ERROR_NO_LINK);

	puts("PASS: saved TLS readiness, certificate-only probe, fragmented raw tunnels, backpressure, bounds and link-loss timeout");
	return 0;
}
