"""Bench-only receive ownership hooks for the pinned ESP8266 SDK."""
def replace(source,anchor,text):
    assert source.count(anchor)==1,('RX trace anchor',anchor)
    return source.replace(anchor,text,1)

def patch_adapter(s):
    s=replace(s,'    void                *buffer;\n','    void                *buffer;\n#ifdef CONFIG_UN_RX_PATH_TRACE\n    uint8_t rx_trace_sta;\n#endif\n')
    s=replace(s,'    if (pa->eb) {','''#ifdef CONFIG_UN_RX_PATH_TRACE
    extern void un_rx_path_free(struct pbuf *, int) __attribute__((weak));
    if (pa->rx_trace_sta && un_rx_path_free) un_rx_path_free(p, pa->eb != NULL);
#endif
    if (pa->eb) {''')
    s=replace(s,'    p = os_malloc(sizeof(struct tcpip_adapter_pbuf));','''#ifdef CONFIG_UN_RX_PATH_TRACE
    extern void un_rx_path_bind(struct pbuf *, const void *, uint16_t, int) __attribute__((weak));
    extern void un_rx_path_failure(unsigned) __attribute__((weak));
    void *rx_original_eb = eb, *rx_copy = NULL;
#endif
    p = os_malloc(sizeof(struct tcpip_adapter_pbuf));''')
    anchor='    // PBUF_RAW means payload = (char *)aio->pbuf + offset(=0)'
    s=replace(s,anchor,'''#if CONFIG_UN_RX_PATH_COPY
    if (netif == esp_netif[ESP_IF_WIFI_STA] && eb) {
        rx_copy = os_malloc(len);
        if (!rx_copy) {
            if (un_rx_path_failure) un_rx_path_failure(26u);
            goto pbuf_err;
        }
        memcpy(rx_copy, buffer, len);buffer = rx_copy;eb = NULL;
    }
#endif
'''+anchor)
    s=replace(s,'    ethernetif_input(netif, pbuf);','''#ifdef CONFIG_UN_RX_PATH_TRACE
    p->rx_trace_sta = netif == esp_netif[ESP_IF_WIFI_STA];
    if (p->rx_trace_sta && un_rx_path_bind) un_rx_path_bind(pbuf, buffer, len, eb != NULL);
    /* Failed allocations leave original driver ownership with the caller. */
    if (rx_copy) esp_wifi_internal_free_rx_buffer(rx_original_eb);
#endif
    ethernetif_input(netif, pbuf);''')
    s=replace(s,'pbuf_err:\n','''pbuf_err:
#ifdef CONFIG_UN_RX_PATH_TRACE
    if (rx_copy) os_free(rx_copy);
#endif
''')
    s=replace(s,'no_mem:\n','''no_mem:
#ifdef CONFIG_UN_RX_PATH_TRACE
    if (netif == esp_netif[ESP_IF_WIFI_STA] && un_rx_path_failure) un_rx_path_failure(10u);
#endif
''')
    anchor='static int tcpip_adapter_sta_recv_cb(void *buffer, uint16_t len, void *eb)\n{\n'
    s=replace(s,anchor,anchor+'''#ifdef CONFIG_UN_RX_PATH_TRACE
    extern void un_rx_path_driver(const void *, uint16_t) __attribute__((weak));
    if (un_rx_path_driver) un_rx_path_driver(buffer, len);
#endif
#ifdef CONFIG_UN_UART_PATH_TRACE
    extern void un_uart_trace_ack_driver(const void *, uint16_t);
    un_uart_trace_ack_driver(buffer, len);
#endif
''')
    return s

def patch_tcp_input(s):
    ack_anchor='  /* Move the payload pointer in the pbuf so that it points to the\n'
    s=replace(s,ack_anchor,'''#ifdef CONFIG_UN_UART_PATH_TRACE
  extern void un_uart_trace_ack_tcp(const void *, uint16_t, uint16_t);
  un_uart_trace_ack_tcp(p->payload, p->len, p->tot_len);
#endif
'''+ack_anchor)
    anchor='  tcphdr = (struct tcp_hdr *)p->payload;'
    s=replace(s,anchor,anchor+'''
#ifdef CONFIG_UN_RX_PATH_TRACE
  extern void un_rx_path_tcp(struct pbuf *) __attribute__((weak));
  extern void un_rx_path_mark(struct pbuf *, unsigned) __attribute__((weak));
  extern void un_rx_path_tcp_error(struct pbuf *, unsigned) __attribute__((weak));
  if (un_rx_path_tcp) un_rx_path_tcp(p);
#endif''')
    s=replace(s,'      TCP_STATS_INC(tcp.chkerr);','''#ifdef CONFIG_UN_RX_PATH_TRACE
      if (un_rx_path_tcp_error) un_rx_path_tcp_error(p, 25u);
#endif
      TCP_STATS_INC(tcp.chkerr);''')
    s=replace(s,'          recv_data = inseg.p;','''#ifdef CONFIG_UN_RX_PATH_TRACE
          if (un_rx_path_mark) un_rx_path_mark(inseg.p, 8u);
#endif
          recv_data = inseg.p;''')
    anchor='        /* We get here if the incoming segment is out-of-sequence. */'
    s=replace(s,anchor,anchor+'''
#ifdef CONFIG_UN_RX_PATH_TRACE
        if (un_rx_path_mark) un_rx_path_mark(inseg.p, 4u);
#endif''')
    # Functions below tcp_input need file-scope declarations too.
    declarations='''#ifdef CONFIG_UN_RX_PATH_TRACE
extern void un_rx_path_mark(struct pbuf *, unsigned) __attribute__((weak));
#endif
'''
    s=replace(s,'void\ntcp_input(',declarations+'void\ntcp_input(')
    anchor='          if (cseg->p->tot_len > 0) {'
    s=replace(s,anchor,anchor+'\n#ifdef CONFIG_UN_RX_PATH_TRACE\n            if (un_rx_path_mark) un_rx_path_mark(cseg->p, 8u);\n#endif')
    return s

def patch_socket_rx(s):
    anchor='    LWIP_DEBUGF(SOCKETS_DEBUG, ("lwip_recv_tcp: buflen='
    assert s.count(anchor)==1
    pos=s.index(anchor)
    s=s[:pos]+'''#ifdef CONFIG_UN_RX_PATH_TRACE
    extern void un_rx_path_mark(struct pbuf *, unsigned) __attribute__((weak));
    if (un_rx_path_mark) un_rx_path_mark(p, 16u);
#endif
'''+s[pos:]
    return s

def patch_wlan(s):
    anchor='if (netif->input(p, netif) != ERR_OK) {'
    s=replace(s,anchor,anchor+'''
#ifdef CONFIG_UN_RX_PATH_TRACE
                extern void un_rx_path_failure(unsigned) __attribute__((weak));
                if (un_rx_path_failure) un_rx_path_failure(11u);
#endif''')
    anchor='    struct pbuf* pbuf = aio->arg;'
    s=replace(s,anchor,anchor+"\n#ifdef CONFIG_UN_UART_PATH_TRACE\n    extern void un_uart_packet_tx_done(struct pbuf *, uint32_t);\n    un_uart_packet_tx_done(pbuf, (uint32_t)aio->ret);\n#endif")
    anchor='    p = ethernetif_transform_pbuf(p);'
    s=replace(s,anchor,"#ifdef CONFIG_UN_UART_PATH_TRACE\n    struct pbuf *trace_original = p;\n#endif\n"+anchor)
    anchor='        LWIP_DEBUGF(NETIF_DEBUG, ("low_level_output: lack memory\\n"));'
    # The unique failure return sits immediately after this debug line.
    s=replace(s,anchor,anchor+"\n#ifdef CONFIG_UN_UART_PATH_TRACE\n        extern int un_uart_packet_tx_begin(struct pbuf *, struct pbuf *, int32_t);\n        un_uart_packet_tx_begin(trace_original, trace_original, -1);\n#endif")
    anchor='    err = ieee80211_output_pbuf(&aio);'
    s=replace(s,anchor,"#ifdef CONFIG_UN_UART_PATH_TRACE\n    extern int un_uart_packet_tx_begin(struct pbuf *, struct pbuf *, int32_t);\n    extern void un_uart_packet_tx_return(int, int32_t);\n    int trace_index = un_uart_packet_tx_begin(p, trace_original, 0);\n#endif\n"+anchor+"\n#ifdef CONFIG_UN_UART_PATH_TRACE\n    un_uart_packet_tx_return(trace_index, err);\n#endif")
    return s
