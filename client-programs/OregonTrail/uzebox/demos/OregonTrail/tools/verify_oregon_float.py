#!/usr/bin/env python3
"""Compare portable FAC arithmetic with captured original-ROM executions."""
import ctypes as C,json,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
class FP(C.Structure):
 _pack_=1
 _fields_=[('mantissa',C.c_uint64),('exponent',C.c_uint8),('negative',C.c_uint8)]
T=C.c_uint8*5

def main():
 source=json.loads((ROOT/'tests/fixtures/float_original.json').read_text())
 with tempfile.TemporaryDirectory() as d:
  so=Path(d)/'fp.so';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC',str(ROOT/'oregon_float.c'),'-o',str(so)],check=True)
  lib=C.CDLL(str(so));ptr=C.POINTER(FP)
  for name in ['Load','Store','Add','Subtract','Multiply','Divide']:getattr(lib,'OregonFloat'+name).argtypes=[ptr,C.POINTER(C.c_uint8)]
  lib.OregonFloatFloor.argtypes=[ptr];lib.OregonFloatFloor.restype=C.c_int32
  def check(v,expected,context):
   actual={'mantissa':v.mantissa if v.exponent else 0,'exponent':v.exponent,'negative':v.negative if v.exponent else 0}
   assert actual==expected,(context,actual,expected)
  def store(v):
   b=T();lib.OregonFloatStore(C.byref(v),b)
   return bytes(b).hex() if b[0] else '0000000000'
  floors=0
  for case in source['cases']:
   v=FP();lib.OregonFloatLoad(C.byref(v),T.from_buffer_copy(bytes.fromhex(case['left'])))
   v.mantissa|=case.get('guard',0)
   getattr(lib,'OregonFloat'+case['operation'])(C.byref(v),T.from_buffer_copy(bytes.fromhex(case['right'])))
   check(v,case['fac'],case)
   if -2147483648<=case['floor']<=2147483647:
    assert lib.OregonFloatFloor(C.byref(v))==case['floor'],case;floors+=1
   assert store(v)==case['stored'],case
  for chain in source['chains']:
   v=FP();lib.OregonFloatLoad(C.byref(v),T.from_buffer_copy(bytes.fromhex(chain['initial'])))
   for step in chain['steps']:
    prior=(v.mantissa,v.exponent,v.negative)
    getattr(lib,'OregonFloat'+step['operation'])(C.byref(v),T.from_buffer_copy(bytes.fromhex(step['operand'])))
    check(v,step['fac'],(chain,step,prior))
   assert store(v)==chain['stored'],chain
 result={'status':'PASS','original_rom_sha256':source['rom_sha256'],'binary_operations':len(source['cases']),
  'signed_integer_conversions':floors,'extended_fac_chains':len(source['chains']),
  'structured_zero_byte_multiplications':source['structured_zero_byte_multiplications'],
  'chain_operations':sum(len(c['steps']) for c in source['chains']),
  'scope':source['scope'],'used_by_release_daily_simulation':True}
 (ROOT/'tests/results/oregon_float_native.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
