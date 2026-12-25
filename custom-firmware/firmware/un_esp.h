/* Included by the upstream UART adapter, after its normal headers. */
#if defined(CONFIG_UN_ENABLE) && (defined(CONFIG_IDF_TARGET_ESP8266) || defined(CONFIG_IDF_TARGET_ESP32C3))
static void un_platform_init(void);
static void un_start(void);
static int32_t un_at_read(uint8_t *,int32_t);
static int32_t un_at_write(uint8_t *,int32_t);
static int32_t un_at_available(void);
static bool un_at_wait(int32_t);
static bool un_uart_notify(int32_t,uint32_t);
static void un_uart_overflow(void);
static void un_uart_error(unsigned);
#if defined(CONFIG_UN_RELAY) || defined(CONFIG_UN_RUNTIME_TRACE) || defined(CONFIG_UN_COPROC)
static void un_at_status(int);
#else
#define un_at_status(status) ((void)(status))
#endif
#else
#define un_platform_init() ((void)0)
#define un_start() ((void)0)
#define un_at_read at_port_read_data
#define un_at_write at_port_write_data
#define un_at_available at_port_get_data_length
#define un_at_wait at_port_wait_write_complete
#define un_uart_notify esp_at_port_recv_data_notify
#define un_uart_overflow() ((void)0)
#define un_uart_error(type) ((void)0)
#define un_at_status(status) ((void)(status))
#endif

#ifdef CONFIG_UN_UART_PATH_TRACE
void un_uart_trace_read(uint8_t *,int32_t,int32_t);
void un_uart_trace_event(unsigned);
unsigned un_uart_trace_page(unsigned,uint8_t [24]);
#endif
