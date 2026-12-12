"""Exercise the actual standalone stock-test controller with deterministic hardware."""
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]

class LocalStockTests(unittest.TestCase):
    def test_backup_confirmation_and_runtime_gates(self):
        source=(ROOT/'avr/bench_main.c').read_text()
        start=source.index('static void local_stock_test(void){')
        controller=source[start:source.index('\n#endif',start)]
        harness=r'''
#include <assert.h>
#include <stdint.h>
#include <setjmp.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#define PSTR(x) (x)
#define strncmp_P strncmp
#define BTN_A 1
#define BTN_B 2
#define BTN_X 4
#define BTN_Y 8
static jmp_buf finished;
static u16 keys[8];static unsigned used,count;
static u8 stage,recovery_file_open;
static u32 done_bytes;
static u8 backup_ok,install_ok,rom_ok,at_ok,restore_ok;
static unsigned backups,installs,restores,loads,version_checks;
static u8 backup_verified,confirmed;
static char esp_at_version[32];
static void UiClear(void){}
static void UiClearRow(u8 r){(void)r;}
static void UiPrint_P(u8 x,u8 y,const char* s){(void)x;(void)y;(void)s;}
static void UiPrint(u8 x,u8 y,const char* s){UiPrint_P(x,y,s);}
static u16 local_button(u16 mask){
 if(used==count)longjmp(finished,1);
 u16 k=keys[used++];assert(k&mask);
 if(backups&&k==BTN_A)confirmed=1;
 return k;
}
static void EspHwResetNormal(void){}
static u8 EspSdBootAt(u32 off,u8 action){assert(!off&&!action);loads++;longjmp(finished,1);}
static u8 open_file(void){return 1;}
static u8 boot_rom(void){return rom_ok;}
static u8 backup(void){backups++;backup_verified=backup_ok;return backup_ok;}
static u8 install_stock(u8 which){assert(which==1&&backup_verified&&confirmed);installs++;return install_ok;}
static u8 restore(void){restores++;return restore_ok;}
static void status(u8 phase,u8 result){(void)result;stage=phase;}
static void EspUartReopen(u32 baud){assert(baud==115200);}
static u8 EspAtEnsureCommandMode(void){return at_ok;}
static u8 EspAtReadVersion(void){version_checks++;return 1;}
static u8 buffer[1024];
#define BUFFER buffer
static u8 BenchStubStart(u8* b){(void)b;return 1;}
static u8 BenchFlashDigest(u32 off,u32 bytes,u8* d){(void)d;assert(!off&&bytes==4096);return 1;}
'''
        cases=r'''
static void run(const u16 *input,unsigned n){
 memcpy(keys,input,n*sizeof(*input));used=0;count=n;
 backups=installs=restores=loads=version_checks=backup_verified=confirmed=0;
 if(!setjmp(finished))local_stock_test();
}
int main(void){
 const u16 cancel[]={BTN_A,BTN_B,BTN_A};
 const u16 install[]={BTN_A,BTN_A,BTN_B};
 const u16 failure[]={BTN_A,BTN_A};
 const u16 restore_cancel[]={BTN_Y,BTN_B,BTN_A};
 const u16 restore_yes[]={BTN_Y,BTN_A,BTN_B};
 const u16 probe[]={BTN_X,BTN_B};
 rom_ok=backup_ok=install_ok=restore_ok=at_ok=1;
 strcpy(esp_at_version,"1.7.4.0 (stock)");
 run(cancel,3);assert(backups==1&&!installs&&!restores&&!loads);
 run(install,3);assert(backups==1&&installs==1&&version_checks==1&&loads==1&&stage==0x80);
 backup_ok=0;run(failure,2);assert(backups==1&&!installs&&!version_checks&&stage==0xff);backup_ok=1;
 rom_ok=0;run(failure,2);assert(!backups&&!installs&&stage==0xff);rom_ok=1;
 install_ok=0;run(install,2);assert(installs==1&&!version_checks&&stage==0xff);install_ok=1;
 strcpy(esp_at_version,"2.3.0.0");run(install,2);assert(installs==1&&version_checks==1&&stage==0xff);
 strcpy(esp_at_version,"1.7.4.0");at_ok=0;run(install,2);assert(installs==1&&!version_checks&&stage==0xff);at_ok=1;
 run(restore_cancel,3);assert(!restores&&!installs);
 run(restore_yes,3);assert(restores==1&&!installs&&loads==1);
 run(probe,2);assert(!backups&&!installs&&!restores&&loads==1);
 return 0;
}
'''
        with tempfile.TemporaryDirectory() as d:
            src=Path(d)/'local.c';binary=Path(d)/'local'
            src.write_text(harness+controller+cases)
            subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',str(src),'-o',str(binary)],check=True)
            subprocess.run([str(binary)],check=True)

if __name__=='__main__':unittest.main()
