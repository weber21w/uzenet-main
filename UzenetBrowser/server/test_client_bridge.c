/* Host hardware boundary for integration of the actual AVR protocol/display C.
 * protocol.c is included before the mock AVR header widens display addresses.
 */
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "protocol.c"
#include "display.c"

uint8_t mock_palette[16];
volatile uint8_t m74_config, m74_discol, sync_phase, sync_pulse;
volatile uintptr_t m74_rows, m74_vaddr, m74_paddr;
static uint8_t mock_ram[128u * 1024u];

void SetRenderingParameters(uint8_t first, uint8_t height)
{ assert(first == 20u && height == 224u); }
uint8_t SDC_Init(sdc_struct_t *card) { assert(card->bufp == NULL); return 0; }
void SDC_Release(void) { }
uint8_t SpiRamInit(void) { return 1; }
void SpiRamReadInto(uint8_t bank, uintptr_t address, void *dst, uintptr_t count)
{
    assert(!bank && count && count <= 32u && address + count <= sizeof mock_ram);
    memcpy(dst, mock_ram + address, count);
}
void SpiRamWriteFrom(uint8_t bank, uintptr_t address, void *src, uintptr_t count)
{
    assert(!bank && count && count <= 32u && address + count <= sizeof mock_ram);
    memcpy(mock_ram + address, src, count);
}
void bridge_init(void)
{
    static const uint8_t mac[6] = {2,17,34,51,68,85};
    memset(mock_ram, 0xa5, sizeof mock_ram);
    BrowserDisplayInit();
    BrowserProtocolInit(mac);
}
unsigned bridge_request(unsigned kind, unsigned event, unsigned argument, uint8_t *out)
{
    if (!BrowserProtocolRequest(kind,event,argument)) return 0;
    memcpy(out,browser_protocol.request,browser_protocol.request_len);
    browser_protocol.tx_pos=browser_protocol.request_len;
    return browser_protocol.request_len;
}
unsigned bridge_retry(uint8_t *out)
{
    BrowserProtocolRetry();
    memcpy(out,browser_protocol.request,browser_protocol.request_len);
    return browser_protocol.request_len;
}
unsigned bridge_receive(const uint8_t *bytes, unsigned count)
{
    unsigned kind=0;
    for (unsigned i=0;i<count;i++) {
        unsigned next=BrowserProtocolReceive(bytes[i]);
        if (next) kind=next;
    }
    return kind;
}
const uint8_t *bridge_ram(void) { return mock_ram; }
const uint8_t *bridge_palette(void) { return mock_palette; }
unsigned bridge_mode(unsigned row) { assert(row<28u); return browser_rows[row].config; }
unsigned bridge_applied(void) { return browser_protocol.applied; }
unsigned bridge_rejected(void) { return browser_protocol.rejected; }
unsigned bridge_waiting(void) { return browser_protocol.waiting; }
