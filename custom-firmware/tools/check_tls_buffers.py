"""Test actual pinned SDK TX functions, with allocator/write boundaries mocked.

Only pointer-offset casts are widened for the64-bit host. This tests buffer
state and API results, not an end-to-end cryptographic connection.
"""
from pathlib import Path
import argparse,re,subprocess,tempfile
from tls_buffer_overlay import patch_dynamic_tx,retain_application_tx
p=argparse.ArgumentParser();p.add_argument('checkout',type=Path);a=p.parse_args()
root=Path(__file__).resolve().parents[1];sdk=a.checkout/'esp-idf'
path='components/mbedtls/mbedtls_v3/port/dynamic/'
original=subprocess.check_output(['git','-C',str(sdk),'show','HEAD:'+path+'esp_mbedtls_dynamic_impl.c'],text=True).replace('\r\n','\n')
wrapper=(sdk/path/'esp_ssl_tls.c').read_text()
def function(s,signature):
    start=s.index(signature);end=s.index('{',start)+1;depth=1
    while depth:
        depth+=(s[end]=='{')-(s[end]=='}');end+=1
    return s[start:end]+'\n'
signatures=['static void esp_mbedtls_set_buf_state(', 'static esp_mbedtls_ssl_buf_states esp_mbedtls_get_buf_state(', 'void esp_mbedtls_free_buf(', 'static void esp_mbedtls_init_ssl_buf(', 'static int tx_buffer_len(', 'static void init_tx_buffer(', 'static int esp_mbedtls_alloc_tx_buf(', 'int esp_mbedtls_setup_tx_buffer(', 'int esp_mbedtls_add_tx_buffer(', 'int esp_mbedtls_free_tx_buffer(']
with tempfile.TemporaryDirectory(prefix='un-tls-buffers-') as folder:
    work=Path(folder)
    for mode in ('original','atomic','retained'):
        broken=mode=='original'
        source=original if broken else patch_dynamic_tx(original)
        if mode=='retained':
            source=retain_application_tx(source)
            assert source==(sdk/path/'esp_mbedtls_dynamic_impl.c').read_text().replace('\r\n','\n')
        body=(root/'tests/tls_buffer_fixture.h').read_text()
        if not broken:body+=re.search(r'#define UN_TLS_BUFFER_FAILURE.*?while \(0\)',source,re.S)[0]+'\n'
        body+=''.join(function(source,s) for s in signatures)
        body=body.replace('(int)ssl->MBEDTLS_PRIVATE','(intptr_t)ssl->MBEDTLS_PRIVATE')
        body+=function(wrapper,'static int tx_done(')
        body+=function(wrapper,'int __wrap_mbedtls_ssl_write(mbedtls_ssl_context *ssl, unsigned char *buf, size_t len)\n{')
        body+=(root/'tests/tls_buffer_main.c').read_text()
        source_path=work/'test.c';source_path.write_text(body)
        for sanitize in (False,True):
            for absent in (False,True):
                flags=['-DEXPECT_BROKEN'] if broken else []
                if mode=='retained':flags+=['-DRETAIN_TX']
                if absent:flags+=['-DNO_TRACE_HOOK']
                if sanitize:flags+=['-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie']
                else:flags+=['-Os','-no-pie']
                command=['cc','-std=gnu99','-Wall','-Wextra','-Werror','-Wno-int-to-pointer-cast','-Wno-unused-variable',*flags,str(source_path),'-o',str(work/'test')]
                subprocess.run(command,check=True);subprocess.run([str(work/'test')],check=True)
print('PASS: baseline bug reproduction and repaired SDK paths, native/ASan/UBSan, with and without diagnostic hook')
