"""Runtime-configurable lwIP TCP receive window cap (zero Wi-Fi disconnect).

Allows the ATmega644 (via COPROC_SYS_NET_BUF_CTL) and firmware subsystems
(BL6 TLS vs LAN Push, AT+USEROTA) to switch lwIP's advertised TCP_WND between
heap-saving (1440-2880 B, 1-2 MSS) and fast-download (5760-8640 B, 4-6 MSS)
profiles at runtime without dropping Wi-Fi or altering struct tcp_pcb ABI.

When the weak hook un_lwip_tcp_wnd_override is absent or returns 0, lwIP
behaves identically to its compile-time TCP_WND constant.
"""


def patch_tcp_wnd(source):
    helper = '''extern u16_t un_lwip_tcp_wnd_override(void) __attribute__((weak));
static struct { const struct tcp_pcb *pcb; u32_t cap; } un_wnd_caps[16];
static u16_t un_tcp_wnd_now(void)
{
  if (!un_lwip_tcp_wnd_override) {
    return (u16_t)TCP_WND;
  }
  u16_t w = un_lwip_tcp_wnd_override();
  if (w == 0u) {
    return (u16_t)TCP_WND;
  }
  if (w < (u16_t)TCP_MSS) {
    w = (u16_t)TCP_MSS;
  }
  if (w > 8640u) {
    w = 8640u;
  }
  return w;
}
static void un_wnd_cap_set(const struct tcp_pcb *pcb, u16_t cap)
{
  size_t i, empty = 16u;
  if (!un_lwip_tcp_wnd_override) {
    return;
  }
  for (i = 0u; i < 16u; ++i) {
    if (un_wnd_caps[i].pcb == pcb) {
      un_wnd_caps[i].cap = (u32_t)cap;
      return;
    }
    if (un_wnd_caps[i].pcb == NULL && empty == 16u) {
      empty = i;
    }
  }
  if (empty < 16u) {
    un_wnd_caps[empty].pcb = pcb;
    un_wnd_caps[empty].cap = (u32_t)cap;
  }
}
static void un_wnd_cap_del(const struct tcp_pcb *pcb)
{
  size_t i;
  for (i = 0u; i < 16u; ++i) {
    if (un_wnd_caps[i].pcb == pcb) {
      un_wnd_caps[i].pcb = NULL;
      un_wnd_caps[i].cap = 0u;
      return;
    }
  }
}
u16_t un_lwip_pcb_wnd_cap(const struct tcp_pcb *pcb)
{
  size_t i;
  if (!un_lwip_tcp_wnd_override) {
    return (u16_t)TCP_WND_MAX(pcb);
  }
  for (i = 0u; i < 16u; ++i) {
    if (un_wnd_caps[i].pcb == pcb && un_wnd_caps[i].cap != 0u) {
      return (u16_t)un_wnd_caps[i].cap;
    }
  }
  return un_tcp_wnd_now();
}
'''
    anchor = '/** Free a tcp pcb */\nvoid\ntcp_free(struct tcp_pcb *pcb)'
    assert source.count(anchor) == 1, 'tcp_free anchor missing'
    source = source.replace(anchor, helper + '\n' + anchor, 1)

    old_free = '  memp_free(MEMP_TCP_PCB, pcb);'
    new_free = '  un_wnd_cap_del(pcb);\n  memp_free(MEMP_TCP_PCB, pcb);'
    assert source.count(old_free) == 1, 'memp_free(MEMP_TCP_PCB) anchor missing'
    source = source.replace(old_free, new_free, 1)

    # 1. tcp_close_shutdown: compare against this PCB's tracked cap so profile switches never cause false RST
    old_close = 'if ((pcb->refused_data != NULL) || (pcb->rcv_wnd != TCP_WND_MAX(pcb))) {'
    new_close = 'if ((pcb->refused_data != NULL) || (pcb->rcv_wnd != (tcpwnd_size_t)un_lwip_pcb_wnd_cap(pcb))) {'
    assert source.count(old_close) == 1, 'tcp_close_shutdown anchor missing'
    source = source.replace(old_close, new_close, 1)

    # 2. tcp_update_rcv_ann_wnd: scale announce step with active window
    old_ann = 'if (TCP_SEQ_GEQ(new_right_edge, pcb->rcv_ann_right_edge + LWIP_MIN((TCP_WND / 2), pcb->mss))) {'
    new_ann = 'if (TCP_SEQ_GEQ(new_right_edge, pcb->rcv_ann_right_edge + LWIP_MIN((u16_t)(un_tcp_wnd_now() / 2u), pcb->mss))) {'
    assert source.count(old_ann) == 1, 'tcp_update_rcv_ann_wnd threshold anchor missing'
    source = source.replace(old_ann, new_ann, 1)

    # 3. tcp_recved: exact unread accounting across mid-connection grow AND RFC-safe shrink (never retract advertised right edge)
    old_recved = '''  rcv_wnd = (tcpwnd_size_t)(pcb->rcv_wnd + len);
  if ((rcv_wnd > TCP_WND_MAX(pcb)) || (rcv_wnd < pcb->rcv_wnd)) {
    /* window got too big or tcpwnd_size_t overflow */
    LWIP_DEBUGF(TCP_DEBUG, ("tcp_recved: window got too big or tcpwnd_size_t overflow\\n"));
    pcb->rcv_wnd = TCP_WND_MAX(pcb);
  } else  {
    pcb->rcv_wnd = rcv_wnd;
  }

  wnd_inflation = tcp_update_rcv_ann_wnd(pcb);

  /* If the change in the right edge of window is significant (default
   * watermark is TCP_WND/4), then send an explicit update now.
   * Otherwise wait for a packet to be sent in the normal course of
   * events (or more window to be available later) */
  if (wnd_inflation >= TCP_WND_UPDATE_THRESHOLD) {'''
    new_recved = '''  if (un_lwip_tcp_wnd_override) {
    u32_t old_cap = (u32_t)un_lwip_pcb_wnd_cap(pcb);
    u32_t new_cap = (u32_t)un_tcp_wnd_now();
    u32_t unread = (old_cap > (u32_t)pcb->rcv_wnd) ? (old_cap - (u32_t)pcb->rcv_wnd) : 0u;
    u32_t rem = (unread > (u32_t)len) ? (unread - (u32_t)len) : 0u;
    u32_t owed = TCP_SEQ_GT(pcb->rcv_ann_right_edge, pcb->rcv_nxt) ? (pcb->rcv_ann_right_edge - pcb->rcv_nxt) : 0u;
    u32_t eff_cap = (new_cap >= (owed + rem)) ? new_cap : (owed + rem);
    if (new_cap < old_cap && eff_cap > old_cap) {
      eff_cap = old_cap;
    }
    if (eff_cap > 8640u) {
      eff_cap = 8640u;
    }
    rcv_wnd = (eff_cap > rem) ? (tcpwnd_size_t)(eff_cap - rem) : 0u;
    pcb->rcv_wnd = rcv_wnd;
    un_wnd_cap_set(pcb, (u16_t)eff_cap);
  } else {
    rcv_wnd = (tcpwnd_size_t)(pcb->rcv_wnd + len);
    if ((rcv_wnd > TCP_WND_MAX(pcb)) || (rcv_wnd < pcb->rcv_wnd)) {
      /* window got too big or tcpwnd_size_t overflow */
      LWIP_DEBUGF(TCP_DEBUG, ("tcp_recved: window got too big or tcpwnd_size_t overflow\\n"));
      pcb->rcv_wnd = TCP_WND_MAX(pcb);
    } else  {
      pcb->rcv_wnd = rcv_wnd;
    }
  }

  wnd_inflation = tcp_update_rcv_ann_wnd(pcb);

  /* If the change in the right edge of window is significant (default
   * watermark is TCP_WND/4), then send an explicit update now.
   * Otherwise wait for a packet to be sent in the normal course of
   * events (or more window to be available later) */
  if (wnd_inflation >= (un_lwip_tcp_wnd_override ? LWIP_MIN((u16_t)(un_tcp_wnd_now() / 4u), pcb->mss) : (u16_t)TCP_WND_UPDATE_THRESHOLD)) {'''
    assert source.count(old_recved) == 1, 'tcp_recved anchor missing'
    source = source.replace(old_recved, new_recved, 1)

    # 4. tcp_connect + tcp_alloc initial receive window (both occurrences)
    old_init = 'pcb->rcv_wnd = pcb->rcv_ann_wnd = TCPWND_MIN16(TCP_WND);'
    new_init = '{ u16_t un_w = un_tcp_wnd_now(); pcb->rcv_wnd = pcb->rcv_ann_wnd = TCPWND_MIN16(un_w); un_wnd_cap_set(pcb, un_w); }'
    assert source.count(old_init) == 2, f'Expected 2 TCPWND_MIN16(TCP_WND) in tcp.c, got {source.count(old_init)}'
    source = source.replace(old_init, new_init)

    # 5. FIN seqno adjustment in tcp_process_refused_data: never increment past PCB cap
    old_fin = '        if (pcb->rcv_wnd != TCP_WND_MAX(pcb)) {\n          pcb->rcv_wnd++;\n        }'
    new_fin = '        if (pcb->rcv_wnd < (tcpwnd_size_t)un_lwip_pcb_wnd_cap(pcb)) {\n          pcb->rcv_wnd++;\n        }'
    assert source.count(old_fin) == 1, 'tcp.c FIN rcv_wnd anchor missing'
    source = source.replace(old_fin, new_fin, 1)

    return source


def patch_tcp_wnd_input(source):
    # FIN seqno adjustment in tcp_input: use PCB's tracked cap
    old_fin = '            if (pcb->rcv_wnd != TCP_WND_MAX(pcb)) {\n              pcb->rcv_wnd++;\n            }'
    new_fin = '            { extern u16_t un_lwip_pcb_wnd_cap(const struct tcp_pcb *pcb); if (pcb->rcv_wnd < (tcpwnd_size_t)un_lwip_pcb_wnd_cap(pcb)) { pcb->rcv_wnd++; } }'
    assert source.count(old_fin) == 1, 'tcp_in.c FIN rcv_wnd anchor missing'
    return source.replace(old_fin, new_fin, 1)
