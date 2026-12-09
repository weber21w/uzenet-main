/* Names exported by the pinned ESP32-C3 UART adapter. */
#define at_port_read_data at_uart_read_data
#define at_port_write_data at_uart_write_data
#define at_port_get_data_length at_uart_get_data_len
#define at_port_wait_write_complete at_uart_wait_tx_done
#define esp_at_uart_port g_at_cmd_port
#define s_at_uart_port_pin g_uart_port_pin
#include "soc/uart_reg.h"
#define UART_STATUS(port) UART_STATUS_REG(port)
#include "esp_random.h"
#include "esp_pm.h"

#if defined(CONFIG_UN_ENABLE) && defined(CONFIG_UN_RELAY)
static esp_pm_lock_handle_t un_sleep_lock;
static bool un_sleep_acquire(void) {
    if (!un_sleep_lock && esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP,0,
                                            "uzenet",&un_sleep_lock)!=ESP_OK)
        return false;
    return esp_pm_lock_acquire(un_sleep_lock)==ESP_OK;
}
static void un_sleep_release(void) {
    esp_pm_lock_release(un_sleep_lock);
}
#endif
