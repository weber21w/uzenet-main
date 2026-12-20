"""Build the private Linux/WSL ESP/TLS test emulator; leave shared sources alone."""
from pathlib import Path
import argparse, hashlib, json, re, shutil, subprocess

parser=argparse.ArgumentParser()
parser.add_argument('--source',type=Path,default=Path('/mnt/c/uzenet-master/build/cuex-publish-20261022'))
source=parser.parse_args().source
dest=Path(__file__).resolve().parents[1]/'build/uzenet-v4-emulator'
dest.mkdir(parents=True,exist_ok=True)
hashes={}
for file in source.iterdir():
    if file.is_file() and (file.suffix in ('.c','.h','.inc','.mk') or file.name in ('Makefile','LICENSE')):
        shutil.copy2(file,dest/file.name)
        hashes[file.name]=hashlib.sha256(file.read_bytes()).hexdigest()
for name in ('microui','third_party'):
    shutil.copytree(source/name,dest/name,dirs_exist_ok=True)
# Headless compatibility with Ubuntu's older SDL, without changing AVR timing.
file=dest/'guicore.c';file.write_text(file.read_text().replace('unused(enable);','(void)enable;'))
file=dest/'cu_haptic.c';file.write_text(re.sub(r'SDL_(?:GameController|Joystick)HasRumble\([^)]*\)',
    '0 /* headless test: no rumble device */',file.read_text()))
# This emulator revision loads Baud but leaves its divisor at the factory value.
# Honor the explicit 9600 boot setting rather than adding game-side baud guessing.
file=dest/'cu_esp_net.c';code=file.read_text()
anchor='st->baud_rate = (auint)strtoul(val, NULL, 10);'
assert code.count(anchor)==1
code=code.replace(anchor,anchor+'\n if(st->baud_rate) st->uart_baud_bits_module_default = st->uart_baud_bits_module = (ESP_UZEBOX_CORE_FREQUENCY + st->baud_rate*4u)/(st->baud_rate*8u)-1u;')
file.write_text(code)
# Observe the actual UDP route without changing packet delivery or timing.
file=dest/'cu_esp_uzenet_net.inc';code=file.read_text()
code=code.replace('static ESP_SOCKET un_socket=ESP_INVALID_SOCKET;',
    'static ESP_SOCKET un_socket=ESP_INVALID_SOCKET;\nstatic unsigned long wolf_relay_tx,wolf_peer_tx,wolf_peer_rx;')
code=code.replace('static void un_net_send(const uint8_t *packet,const uint8_t address[6]) {',
    'static void un_net_send(const uint8_t *packet,const uint8_t address[6]) {\n    if(!memcmp(address,un_client.endpoint,6))wolf_relay_tx++;else wolf_peer_tx++;')
code=code.replace('else (void)ud_receive(&un_client,packet,(size_t)n,address,now);',
    'else if(ud_receive(&un_client,packet,(size_t)n,address,now))wolf_peer_rx++;')
code=code.replace('    if(un_client.state==UC_FAILED)un_net_disconnect();',
    '''    {static uint32_t reported; if(now-reported>=1000 && un_client.state>=UC_BINDING){
      reported=now;fprintf(stderr,"WOLF_UDP state=%u error=%u direct=%u frame=%lu relay_tx=%lu peer_tx=%lu peer_rx=%lu\\n",un_client.state,un_client.error,ud_mask(&un_client,now),(unsigned long)un_client.next,wolf_relay_tx,wolf_peer_tx,wolf_peer_rx);fflush(stderr);
    }}
    if(un_client.state==UC_FAILED)un_net_disconnect();''')
assert 'wolf_peer_rx++' in code
file.write_text(code)
command=['make','-B','-j2','TSYS=linux','FLAG_HEADLESS=1','FLAG_MICROUI=0',
         'FLAG_OPENSSL=1','FLAG_REMOTE_ROMS=0','FLAG_REMOTE_ROMS_LIBCURL=0']
with (dest/'build.log').open('w') as log:
    subprocess.run(command,cwd=dest,stdout=log,stderr=subprocess.STDOUT,check=True)
(dest/'source.json').write_text(json.dumps({'source':str(source),'source_sha256':hashes,'command':command},indent=2)+'\n')
print(dest/'cuzebox')
