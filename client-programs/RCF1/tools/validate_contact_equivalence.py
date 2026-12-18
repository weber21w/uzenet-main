"""Compare bounded contact arithmetic with the former 32-bit implementation."""
from pathlib import Path
import re,subprocess,shutil,tempfile
R=Path(__file__).resolve().parents[1]
s=(R/'rcp_contact.c').read_text()
s=s.replace('int16_t proj,oo=(int16_t)tx_*tx_+(int16_t)ty_*ty_;','int32_t proj,oo=(int32_t)tx_*tx_+(int32_t)ty_*ty_;').replace('proj=ex*tx_+ey*ty_;','proj=(int32_t)ex*tx_+(int32_t)ey*ty_;')
a=s.index('/* Exact signed fraction'); b=s.index('px_=',a)
s=s[:a]+'int16_t t=(int16_t)((proj*256)/oo);\n            '+s[b:]
s=s.replace('RcpCarsCollideOwned','RcpCarsCollideOwnedReference')
s=s.replace('uint8_t RcpCarsCollide(','uint8_t RcpCarsCollideReference(')
with tempfile.TemporaryDirectory() as tmp:
 ref=Path(tmp)/'reference.c';ref.write_text(s);exe=Path(tmp)/'contact'
 subprocess.run([shutil.which('gcc'),'-O2','-std=c99','-Itools/nes_equiv/shim','-I.','tools/contact_equivalence_test.c','car_physics.c','rcp_contact.c','assets/track_surface.c',str(ref),'-o',str(exe)],cwd=R,check=True)
 subprocess.run([str(exe)],check=True)
