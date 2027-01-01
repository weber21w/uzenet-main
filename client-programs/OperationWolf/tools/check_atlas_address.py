"""Execute the linked native cache/address path against the former table formula."""
import hashlib,json,subprocess
from check_spi_timing import SPI,OUT

def main():
 elf=OUT/'OPWOLF.elf'
 sym={p[2]:int(p[0],16)&65535 for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines()if len(p:=l.split())==3}
 cpu=SPI(elf);cases=0
 for offset in range(0,6144,2):
  cpu.setword(30,offset);cpu.r[24]=(offset//16)%8;cpu.r[18]=91
  cpu.run(sym['WolfReadAtlas'],-1)
  address=0xa140+(offset//192)*512+offset%192
  assert bytes(cpu.r[24:26])==cpu.ram[address:address+2],(offset,address,list(cpu.r[24:26]),list(cpu.ram[address:address+2]))
  assert cpu.r[18]==91 and cpu.r[1]==0
  cases+=1
 r={'status':'passed','cases':cases,'scope':'Linked AVR tile cache and computed address path; all atlas byte pairs and all eight cache slots.',
 'uze_sha256':hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest()}
 (OUT/'atlas-address-checks.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
if __name__=='__main__':main()
