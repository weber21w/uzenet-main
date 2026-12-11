#!/usr/bin/env python3
"""Compile the real UART decimal helpers; check all bytes including 100..109."""
from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1];s=(r/'UzenetRadio.c').read_text()
a=s.index('static uint8_t decimal_digits_u8(');b=s.index('static uint8_t send_index_command_P',a)
code='''#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
static char got[4];static unsigned used;
static void uart_put(uint8_t c){assert(used<3);got[used++]=c;}
'''+s[a:b]+'''
int main(void){for(unsigned v=0;v<256;++v){char expected[4];snprintf(expected,sizeof(expected),"%u",v);
 memset(got,0,sizeof(got));used=0;uart_send_decimal_u8(v);assert(!strcmp(got,expected));
 assert(used==decimal_digits_u8(v));}puts("PASS: real UART decimal helpers, every index/volume byte including three-digit values");}
'''
with tempfile.TemporaryDirectory(prefix='radio-decimal-') as d:
 p=Path(d);(p/'test.c').write_text(code)
 subprocess.run(['gcc','-std=c11','-Wall','-Wextra','-Werror',str(p/'test.c'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
