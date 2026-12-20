#include <assert.h>
#include <string.h>

#include <uzebox.h>

volatile uint8_t UBRR0H;
volatile uint8_t UBRR0L;
volatile uint8_t UCSR0A;
volatile uint8_t UCSR0B;
volatile uint8_t UCSR0C;

static u8 mock_rx[64];
static u8 mock_rx_length;
static u8 mock_rx_position;
static u8 mock_tx[64];
static u8 mock_tx_length;
static u8 mock_tx_limit;
static u8 mock_rx_init_count;
static u8 mock_tx_init_count;

s16 UartReadChar(void)
{
	if (mock_rx_position >= mock_rx_length) {
		return -1;
	}
	return mock_rx[mock_rx_position++];
}

s8 UartSendChar(u8 data)
{
	if (mock_tx_length >= mock_tx_limit) {
		return -1;
	}
	mock_tx[mock_tx_length++] = data;
	return 0;
}

void InitUartTxBuffer(void)
{
	mock_tx_init_count++;
}

void InitUartRxBuffer(void)
{
	mock_rx_init_count++;
}

#include "../ba_uzenet.c"

int main(void)
{
	BA_UzeNetPacket packet;
	u16 frame;
	u16 buttons;
	u8 encoded[BA_UZENET_MAX_FRAME];
	u8 payload[4] = {0x22u, 0x11u, 0x44u, 0x33u};
	u8 encoded_length;

	mock_tx_limit = sizeof(mock_tx);
	BA_UzeNetInit();
	assert(UBRR0H == 0u);
	assert(UBRR0L == 46u);
	assert(UCSR0A == 0u);
	assert(UCSR0C == ((1u << UCSZ01) | (1u << UCSZ00)));
	assert(UCSR0B == ((1u << RXEN0) | (1u << TXEN0)));
	assert(mock_rx_init_count == 1u);
	assert(mock_tx_init_count == 1u);

	/* A full packet is placed in the kernel TX ring without blocking. */
	assert(BA_UzeNetQueueInput(0x1122u, 0x3344u));
	BA_UzeNetPoll();
	assert(mock_tx_length == 11u);
	assert(!BA_UzeNetTxBusy());

	/* A full kernel ring leaves the unsent suffix pending for the next poll. */
	mock_tx_length = 0u;
	mock_tx_limit = 5u;
	assert(BA_UzeNetQueueInput(0x1122u, 0x3344u));
	BA_UzeNetPoll();
	assert(mock_tx_length == 5u);
	assert(BA_UzeNetTxBusy());
	mock_tx_limit = sizeof(mock_tx);
	BA_UzeNetPoll();
	assert(mock_tx_length == 11u);
	assert(!BA_UzeNetTxBusy());

	/* RX bytes collected by the kernel are drained and parsed in one poll. */
	encoded_length = BA_UzeNetEncodePacket(BA_UZENET_PACKET_INPUT, 4u,
			payload, sizeof(payload), encoded, sizeof(encoded));
	memcpy(mock_rx, encoded, encoded_length);
	mock_rx_length = encoded_length;
	mock_rx_position = 0u;
	BA_UzeNetPoll();
	assert(BA_UzeNetReceivePacket(&packet));
	assert(packet.sequence == 4u);
	assert(BA_UzeNetDecodeInput(&packet, &frame, &buttons));
	assert(frame == 0x1122u);
	assert(buttons == 0x3344u);

	/* Two back-to-back frames are delivered in order without an RX overrun. */
	{
		u8 second[BA_UZENET_MAX_FRAME];
		u8 second_payload[2] = {0x78u, 0x56u};
		u8 second_length = BA_UzeNetEncodePacket(BA_UZENET_PACKET_PING, 5u,
				second_payload, sizeof(second_payload), second, sizeof(second));
		BA_UzeNetReset();
		memcpy(mock_rx, encoded, encoded_length);
		memcpy(mock_rx + encoded_length, second, second_length);
		mock_rx_length = (u8)(encoded_length + second_length);
		mock_rx_position = 0u;
		BA_UzeNetPoll();
		assert(mock_rx_position == encoded_length);
		assert(BA_UzeNetReceivePacket(&packet));
		assert(packet.sequence == 4u);
		BA_UzeNetPoll();
		assert(mock_rx_position == mock_rx_length);
		assert(BA_UzeNetReceivePacket(&packet));
		assert(packet.type == BA_UZENET_PACKET_PING);
		assert(packet.sequence == 5u);
		assert(BA_UzeNetGetStats()->receive_overruns == 0u);
	}

	return 0;
}
