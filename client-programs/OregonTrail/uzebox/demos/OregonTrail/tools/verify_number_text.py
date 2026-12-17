#!/usr/bin/env python3
"""Check original numeric disk serialization, separately from live FAC state."""
import ctypes as C,json,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 source=json.loads((ROOT/'tests/fixtures/number_text_original.json').read_text());T=C.c_uint8*5
 with tempfile.TemporaryDirectory() as d:
  so=Path(d)/'number.so';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC',str(ROOT/'oregon_float.c'),'-o',str(so)],check=True)
  lib=C.CDLL(str(so));lib.OregonNumberTextRoundtrip.argtypes=[C.POINTER(C.c_uint8),C.POINTER(C.c_uint8)]
  lib.OregonNumberToText.argtypes=[C.c_char_p,C.POINTER(C.c_uint8)];lib.OregonNumberFromText.argtypes=[C.POINTER(C.c_uint8),C.c_char_p]
  for case in source['cases']:
   out=T();lib.OregonNumberTextRoundtrip(out,T.from_buffer_copy(bytes.fromhex(case['before'])))
   assert bytes(out).hex()==case['after'],(case,bytes(out).hex())
   text=C.create_string_buffer(16);lib.OregonNumberToText(text,T.from_buffer_copy(bytes.fromhex(case['before'])))
   assert text.value.decode()==case['text'],(case,text.value)
   lib.OregonNumberFromText(out,text.value);assert bytes(out).hex()==case['after'],(case,'FIN',bytes(out).hex())
 report={'status':'PASS','original_fout_fin_roundtrips':len(source['cases']),'scope':source['scope']}
 (ROOT/'tests/results/number_text_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
