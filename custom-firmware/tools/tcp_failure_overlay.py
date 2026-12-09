"""Failure-only call-site evidence from the pinned lwIP reset paths."""
def patch_abort(source):
    source='#include <stdint.h>\n#include <errno.h>\nextern void un_tcp_abort_mark(const void *, unsigned) __attribute__((weak));\n'+source
    old='''tcp_abort(struct tcp_pcb *pcb)
{
  tcp_abandon(pcb, 1);
}'''
    new='''tcp_abort(struct tcp_pcb *pcb)
{
  int saved_errno = errno;
  if (un_tcp_abort_mark) un_tcp_abort_mark(pcb, (unsigned)(uintptr_t)__builtin_return_address(0));
  errno = saved_errno;
  tcp_abandon(pcb, 1);
  saved_errno = errno;
  if (un_tcp_abort_mark) un_tcp_abort_mark(NULL, 0);
  errno = saved_errno;
}'''
    assert source.count(old)==1
    return source.replace(old,new,1)

def patch_reset(source):
    source='#include <stdint.h>\n#include <errno.h>\nextern void un_tcp_reset_mark(const void *, unsigned, unsigned, unsigned, unsigned, unsigned) __attribute__((weak));\n'+source
    start=source.index('\ntcp_rst(')
    anchor='  optlen = LWIP_TCP_OPT_LENGTH_SEGMENT(0, pcb);'
    index=source.index(anchor,start)
    code='''  int saved_errno = errno;
  if (un_tcp_reset_mark) un_tcp_reset_mark(pcb,
    (unsigned)(uintptr_t)__builtin_return_address(0), pcb ? (unsigned)pcb->state : 255u,
    seqno, ackno, remote_port);
  errno = saved_errno;

'''
    return source[:index]+code+source[index:]
