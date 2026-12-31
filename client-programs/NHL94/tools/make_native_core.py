#!/usr/bin/env python3
"""Generate a small command dispatcher for the compiled gameplay firmware.
The shared core stays intact for reference tests and other applications.
"""
import argparse,re
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
KEEP='ASYNC_POLL PING EXIT ARENA_RESET SET_BAUD NATIVE_MODEL FLASH_INFO FLASH_SLOT FLASH_WRITE FLASH_READ PERF FW_INFO DIAG SYS_CTL'.split()
def generate(source):
 allowed=' || '.join('(op)==COPROC_CMD_'+n for n in KEEP)
 # The header's opcode is uint8_t: disabled case values are provably outside
 # its range. The compiler removes them; normal section GC removes their callees.
 macros='#define NHL_PROFILE_ALLOWED(op) ('+allowed+')\n#define NHL_PROFILE_CASE(op) (NHL_PROFILE_ALLOWED(op)?(op):256u+(op))\n'
 source=re.sub(r'case (COPROC_CMD_\w+)\s*:',r'case NHL_PROFILE_CASE(\1):',source)
 for name,body in [('coproc_ctx_capabilities','return (ctx->plat.flash_info_fn && ctx->plat.flash_read_fn && ctx->plat.flash_write_fn) ? COPROC_CAP_FLASH_CACHE : 0u;'),('coproc_ctx_ext_capabilities','(void)ctx;return 0u;')]:
  at=source.index(name+'(');start=source.index('{',at);depth=1;end=start+1
  while depth:
   depth+=(source[end]=='{')-(source[end]=='}');end+=1
  source=source[:start+1]+'\n    '+body+'\n'+source[end-1:]
 return '#include "uzenet_coproc.h"\n'+macros+source
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--out',type=Path,required=True);a=p.parse_args();a.out.write_text(generate((ROOT/'vendor/coproc/src/uzenet_coproc.c').read_text()))
