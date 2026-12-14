#include "Network.h"

#include <avr/io.h>
#include <avr/pgmspace.h>
#include <string.h>
#include <uzebox.h>

#include "../../uzenet-uzebox-client/uzenet_boot_client.h"
#include "../../uzenet-uzebox-client/uzenet_rom_identity.h"

UZENET_ROM_IDENTITY_DEFINE(lichess_identity, "UZCHESS1", 3);

#define UN_TUNNEL_BUFFER 64
#define UN_SEND_BUFFER 32
#define UN_LINK_TIMEOUT 1800
#define UN_LOGIN_TIMEOUT 300
#define UN_HEARTBEAT_INTERVAL 300
#define UN_HEARTBEAT_TIMEOUT 900

volatile uint8_t uzenet_step;
volatile uint8_t uzenet_error;

static uint16_t step_frames;
static uint16_t frames_without_pong;
static uint8_t saw_pong;
static uint8_t send_buffer[UN_SEND_BUFFER];
static uint8_t send_length;
static uint8_t send_sent;

static const uint8_t lichess_rom_id[8] PROGMEM = {
	'U', 'Z', 'C', 'H', 'E', 'S', 'S', '1'
};

static struct {
	uint8_t login_got;
	uint8_t state;
	uint8_t tunnel;
	uint8_t wanted;
	uint8_t got;
	uint8_t payload[UN_TUNNEL_BUFFER];
} room_rx;

static void fail(uint8_t error) {
	uzenet_error = error;
	uzenet_step = UN_STEP_ERROR;
}

static void uart_boot_9600(void) {
	UCSR0B = 0;
	UBRR0H = 1;
	UBRR0L = 0x74;
	UCSR0A = (1 << U2X0);
	UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);
	UCSR0B = (1 << RXEN0) | (1 << TXEN0);
	InitUartRxBuffer();
	InitUartTxBuffer();
}

static uint8_t queue_raw_send(const uint8_t *data, uint8_t length) {
	if (send_sent < send_length || length == 0 || length > sizeof(send_buffer)) {
		return 0;
	}
	memcpy(send_buffer, data, length);
	send_length = length;
	send_sent = 0;
	return 1;
}

static void pump_tx(void) {
	while (send_sent < send_length && !IsUartTxBufferFull()) {
		UartSendChar(send_buffer[send_sent++]);
	}
}

static void room_feed(uint8_t byte) {
	if (uzenet_step == UN_STEP_WAIT_LINK) {
		if (byte == UZENET_EVT_LINK_PONG) saw_pong = 1;
		return;
	}
	if (uzenet_step == UN_STEP_LOGIN) {
		if (room_rx.login_got == 0 && byte != UZENET_EVT_RSVP_RESULT) return;
		if (++room_rx.login_got == UZENET_BOOT_MAX_RSVP_BYTES) {
			uzenet_step = UN_STEP_READY;
			step_frames = 0;
			frames_without_pong = 0;
		}
		return;
	}
	if (uzenet_step != UN_STEP_READY) return;
	if (room_rx.state == 0) {
		if (byte == UZENET_EVT_LINK_PONG) {
			frames_without_pong = 0;
		} else if ((byte & 0xF0) == 0xF0) {
			room_rx.tunnel = byte & 0x0F;
			room_rx.state = 1;
		}
		return;
	}
	if (room_rx.state == 1) {
		room_rx.wanted = byte;
		room_rx.got = 0;
		room_rx.state = byte ? 2 : 0;
		if (!byte) Uzenet_OnTunnelFrame(room_rx.tunnel, room_rx.payload, 0);
		return;
	}
	if (room_rx.got < sizeof(room_rx.payload)) {
		room_rx.payload[room_rx.got] = byte;
	}
	if (++room_rx.got == room_rx.wanted) {
		room_rx.state = 0;
		if (room_rx.wanted <= sizeof(room_rx.payload)) {
			Uzenet_OnTunnelFrame(room_rx.tunnel, room_rx.payload, room_rx.wanted);
		} else if (room_rx.tunnel == 6) {
			fail(UN_ERROR_RX_OVERFLOW);
		}
	}
}

void Uzenet_Init(void) {
	UZENET_ROM_IDENTITY_KEEP(lichess_identity);
	uzenet_error = UN_ERROR_NONE;
	uzenet_step = UN_STEP_WAIT_LINK;
	step_frames = frames_without_pong = 0;
	send_length = send_sent = saw_pong = 0;
	memset(&room_rx, 0, sizeof(room_rx));
	uart_boot_9600();
	/* Release boot/reset to their 3.3 V pull-ups; preserve a live saved link. */
	PORTA &= (uint8_t)~(1 << PA7);
	DDRA &= (uint8_t)~(1 << PA7);
	PORTD &= (uint8_t)~(1 << PD3);
	DDRD &= (uint8_t)~(1 << PD3);
}

void Uzenet_Retry(void) {
	Uzenet_Init();
}

void Uzenet_Update(void) {
	uint8_t count = UartUnreadCount();
	if (count > 192) fail(UN_ERROR_RX_OVERFLOW);
	while (count--) {
		int16_t value = UartReadChar();
		if (value >= 0) room_feed((uint8_t)value);
	}
	if (uzenet_step != UN_STEP_ERROR) pump_tx();
}

void Uzenet_FrameTick(void) {
	uint8_t probe[UZENET_BOOT_PROBE_BYTES];
	uint8_t ping = UZENET_CMD_LINK_PING;
	if (uzenet_step == UN_STEP_ERROR) return;
	++step_frames;
	switch (uzenet_step) {
	case UN_STEP_WAIT_LINK:
		if (saw_pong) {
			probe[0] = UZENET_CMD_ROM_IDENTIFY;
			for (uint8_t i = 0; i < sizeof(lichess_rom_id); ++i) {
				probe[1 + i] = pgm_read_byte(&lichess_rom_id[i]);
			}
			probe[9] = UZENET_CMD_SET_AUTO_FILTER;
			probe[10] = probe[11] = 0;
			probe[12] = UZENET_CMD_CHECK_RSVP;
			probe[13] = 0;
			if (queue_raw_send(probe, sizeof(probe))) {
				uzenet_step = UN_STEP_LOGIN;
				step_frames = 0;
			}
		} else if (step_frames == 1 || step_frames % 60 == 0) {
			(void)queue_raw_send(&ping, 1);
		}
		if (step_frames > UN_LINK_TIMEOUT) fail(UN_ERROR_NO_LINK);
		break;
	case UN_STEP_LOGIN:
		if (step_frames > UN_LOGIN_TIMEOUT) fail(UN_ERROR_LOGIN);
		break;
	case UN_STEP_READY:
		if (++frames_without_pong > UN_HEARTBEAT_TIMEOUT) {
			fail(UN_ERROR_NO_LINK);
		} else if (step_frames % UN_HEARTBEAT_INTERVAL == 0) {
			(void)queue_raw_send(&ping, 1);
			step_frames = 0;
		}
		break;
	default:
		break;
	}
}

void __attribute__((weak)) Uzenet_OnFrame(void) {}

void Uzenet_WaitVsync(uint8_t frames) {
	while (frames--) {
		for (;;) {
			Uzenet_Update();
			if (GetVsyncFlag()) {
				ClearVsyncFlag();
				break;
			}
		}
		Uzenet_FrameTick();
		Uzenet_Update();
		Uzenet_OnFrame();
	}
}

uint8_t Uzenet_IsReady(void) {
	return uzenet_step == UN_STEP_READY;
}

uint8_t Uzenet_TxIdle(void) {
	return send_sent == send_length;
}

uint8_t Uzenet_TrySendTunnel(uint8_t tunnel, const void *payload, uint8_t length) {
	uint8_t frame[UN_SEND_BUFFER];
	if (!Uzenet_IsReady() || tunnel > 15 || payload == 0
		|| length > sizeof(frame) - 2) return 0;
	frame[0] = 0xF0 | tunnel;
	frame[1] = length;
	memcpy(frame + 2, payload, length);
	return queue_raw_send(frame, length + 2);
}
