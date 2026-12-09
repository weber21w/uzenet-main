"""Run the actual C generator against a local receiver and PC frame protocol."""
from pathlib import Path
import tempfile,subprocess,socket,threading,sys,json
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R.parent/'client-programs/UzenetNetBench'));import protocol as nb
with tempfile.TemporaryDirectory()as directory:
 t=Path(directory);listener=socket.socket();listener.bind(('127.0.0.1',0));listener.listen(1);port=listener.getsockname()[1];received=bytearray();errors=[]
 def receive():
  try:
   conn,_=listener.accept()
   with conn:
    while True:
     b=conn.recv(8192)
     if not b:break
     received.extend(b)
  except Exception as exc:errors.append(repr(exc))
 thread=threading.Thread(target=receive);thread.start()
 files={'sdkconfig.h':'#define CONFIG_UN_RADIO_GENERATOR 1\n','freertos/FreeRTOS.h':'#include <stdint.h>\ntypedef uint32_t TickType_t;\n#define portTICK_PERIOD_MS 1\n','freertos/task.h':'#include "FreeRTOS.h"\nTickType_t xTaskGetTickCount(void);void vTaskDelay(TickType_t);\n','lwip/sockets.h':'''#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <unistd.h>
#define lwip_socket socket
#define lwip_connect connect
#define lwip_select select
#define lwip_fcntl fcntl
#define lwip_getsockopt getsockopt
#define lwip_setsockopt setsockopt
#define lwip_send test_send
#define lwip_close close
ssize_t test_send(int,const void *,size_t,int);
'''}
 for name,data in files.items():p=t/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_text(data)
 (t/'test.c').write_text('''#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdint.h>
#include <time.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <stdio.h>
#include <signal.h>
static int force_error;
ssize_t test_send(int fd,const void *p,size_t n,int flags){if(force_error){errno=EIO;return -1;}if(n>37)n=37;return send(fd,p,n,flags);}
uint32_t xTaskGetTickCount(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint32_t)((uint64_t)t.tv_sec*1000+t.tv_nsec/1000000);}
void vTaskDelay(uint32_t n){struct timespec t={0,n*1000000};nanosleep(&t,0);}
int un_radio_generate(unsigned,unsigned,uint32_t *);
int main(void){signal(SIGPIPE,SIG_IGN);uint32_t out[3];
 assert(un_radio_generate(0,1,out)==6);assert(un_radio_generate(24000,0,out)==6);assert(un_radio_generate(1000,500,out)==6);
 assert(un_radio_generate(24000,454,out)==0);assert(out[0]==239712&&out[2]==0);printf("actual generator: %u bytes, %u ms, partial sends PASS\\n",out[0],out[1]);return 0;}
''')
 cmd=['gcc','-D_POSIX_C_SOURCE=200809L','-O1','-g','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-fno-pie','-no-pie','-I'+str(t),'-I'+str(R/'include'),'-DUN_RADIO_HOST="127.0.0.1"',f'-DUN_RADIO_PORT={port}',str(t/'test.c'),str(R/'firmware/un_radio_generator.c'),str(R/'src/un_uart_path.c'),'-o',str(t/'test')]
 subprocess.run(cmd,check=True);subprocess.run([str(t/'test')],check=True,timeout=30);thread.join(5);listener.close();assert not thread.is_alive()and not errors,errors
 expected=b''.join(nb.frame(1,i,0x1336597c,nb.UP)for i in range(454))+b'UZR1';assert bytes(received)==expected,(len(received),len(expected))
 print(json.dumps(dict(passed=True,actual_C_ASan_UBSan=True,frames_verified_by_PC_protocol=454,forced_partial_send_bytes=37,wire_bytes=len(received),invalid_parameters_rejected=3)))
