"""Read-only heap and UART snapshots for the pinned ESP8266 SDK."""
HEAP_PROBE = r'''
/* Once-per-second diagnostic only. Use the allocator's own region lock,
 * tagged-list helpers and header/alignment rules; never probe by allocating. */
void un_heap_largest_blocks(uint32_t *largest8, uint32_t *largest32)
{
    *largest8 = *largest32 = 0;
    for (size_t num = 0; num < g_heap_region_num; ++num) {
        uint32_t caps = g_heap_region[num].caps;
        if (!(caps & (MALLOC_CAP_8BIT | MALLOC_CAP_32BIT))) continue;
        _heap_caps_lock(num);
        bool trace = false;
#ifdef CONFIG_HEAP_TRACING
        trace = __g_heap_trace_mode == HEAP_TRACE_LEAKS;
#endif
        size_t header = mem_blk_head_size(trace), largest = 0;
        for (mem_blk_t *b = g_heap_region[num].free_blk;
             b && !mem_blk_is_end(b); b = mem_blk_next(b)) {
            if (!mem_blk_is_used(b)) {
                size_t size = blk_link_size(b);
                if (size >= header && size - header > largest) largest = size - header;
            }
        }
        _heap_caps_unlock(num);
        if ((caps & MALLOC_CAP_8BIT) && largest > *largest8) *largest8 = largest;
        if ((caps & MALLOC_CAP_32BIT) && largest > *largest32) *largest32 = largest;
    }
}
'''
UART_PROBE = r'''
/* Maximum item the existing software TX ring can currently accept. This
 * includes its normal item/wrap constraints, not just unused payload bytes. */
unsigned un_uart_tx_headroom(unsigned uart_num)
{
    if (uart_num >= UART_NUM_MAX || !p_uart_obj[uart_num] ||
        !p_uart_obj[uart_num]->tx_ring_buf) return UINT32_MAX;
    return xRingbufferGetCurFreeSize(p_uart_obj[uart_num]->tx_ring_buf);
}
'''
def patch_heap(source):
    assert source.count('size_t heap_caps_get_free_size(uint32_t caps)') == 1
    return source + '\n' + HEAP_PROBE
def patch_uart(source):
    assert source.count('esp_err_t uart_get_buffered_data_len(') == 1
    return source + '\n' + UART_PROBE
