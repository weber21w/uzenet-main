from pathlib import Path
import argparse,hashlib,ipaddress,json,re,shutil,subprocess

ROOT=Path(__file__).resolve().parent
p=argparse.ArgumentParser();p.add_argument('--host',required=True);p.add_argument('--port',type=int,default=18081)
p.add_argument('--baud',type=int,choices=(115200,447443),default=447443)
p.add_argument('--tls',action='store_true');p.add_argument('--stock-features',action='store_true')
p.add_argument('--udp',action='store_true')
p.add_argument('--feature-mask',type=lambda s:int(s,16))
p.add_argument('--tag',default='')
p.add_argument('--direct-open-ap',action='store_true',help='Runtime-only join of fixed open Uzenet-Direct-Test bench AP at10.42.0.1; no saved WiFi change')
p.add_argument('--rejoin-saved-ap',action='store_true',help='Runtime-only disconnect/reconnect using existing opaque WiFi settings; no credentials read or changed')
p.add_argument('--wifi-sleep',type=int,choices=(0,1),help='Separate runtime-only stock WiFi sleep comparison after SYSSTORE=0')
p.add_argument('--radio-generator',action='store_true',help='ESP-generated stream; UART stays quiet during TCP transfer')
p.add_argument('--packet-path-trace',action='store_true',help='Isolated bounded packet metadata readout; requires tagged build')
a=p.parse_args();host=str(ipaddress.IPv4Address(a.host));assert ipaddress.ip_address(host).is_private
assert not(a.tls and a.udp)
assert not(a.stock_features and a.feature_mask is not None)
mask=a.feature_mask if a.feature_mask is not None else(0 if a.stock_features else 0x3ffe)
assert 0<=mask<=0x3fff
assert not a.radio_generator or(a.tag and a.packet_path_trace and not a.tls and not a.udp and host=='10.83.244.186'),'Generator requires isolated tagged packet trace at fixed bench host'
assert not a.packet_path_trace or a.tag,'Packet trace requires a separate tagged build'
assert not a.tag or re.fullmatch('[a-z0-9_-]{1,40}',a.tag)
assert 1024<=a.port<=65535
assert not a.direct_open_ap or(host=='10.42.0.1'and a.tag and not a.tls),'Direct AP requires explicit tagged local plain-TCP test'
assert not a.rejoin_saved_ap or(a.tag and not a.direct_open_ap),'Saved-AP rejoin requires a separate tagged comparison'
assert a.wifi_sleep is None or(a.tag and not a.direct_open_ap and not a.rejoin_saved_ap),'Sleep comparison requires a separate tagged build'
mode='ssl'if a.tls else'udp'if a.udp else'tcp'
suffix='-stock'if not mask else'-radio'if mask==0x3ffe else'-features_'+format(mask,'04x')
name=f'{mode}-{host.replace(".","_")}-{a.port}-{a.baud}'+suffix
if a.tag:name+='-'+a.tag
out=ROOT/'build'/name;out.mkdir(parents=True,exist_ok=True)
config={'NB_BAUD':a.baud,'NB_TLS':int(a.tls),'NB_UDP':int(a.udp),'NB_RADIO_FEATURES':int(bool(mask)),
        'NB_DIRECT_OPEN_AP':int(a.direct_open_ap),
        'NB_REJOIN_SAVED_AP':int(a.rejoin_saved_ap),
        'NB_PACKET_TRACE':int(a.packet_path_trace),
        'NB_RADIO_GENERATOR':int(a.radio_generator),
        'NB_SLEEP_OVERRIDE':-1 if a.wifi_sleep is None else a.wifi_sleep,
        'NB_FEATURE_MASK':mask,'NB_FEATURE_COMMAND':f'AT+F={mask:04X}\r\n',
        'NB_UART_COMMAND':f'AT+UART_CUR={a.baud},8,1,0,0\r\n',
        'NB_CONNECT_COMMAND':f'AT+CIPSTART="{mode.upper()}","{host}",{a.port}\r\n'}
(out/'config.h').write_text(''.join('#define '+k+' '+(json.dumps(v)if isinstance(v,str)else str(v))+'\n'for k,v in config.items()))
def run(args,**kw):subprocess.run([str(s)for s in args],check=True,**kw)
elf=out/'netbench.elf';run(['avr-gcc','-mmcu=atmega644','-DF_CPU=28636360UL','-Os','-std=gnu99','-Wall','-Wextra','-Werror','-ffunction-sections','-fdata-sections','-I',out,'-Wl,--gc-sections,-Map='+str(out/'netbench.map'),ROOT/'main.c','-o',elf])
run(['avr-size',elf]);run(['avr-objcopy','-O','ihex','-R','.eeprom',elf,out/'netbench.hex'])
source=Path('/home/datastream/dev/uzebox-master/tools/packrom/packrom.cpp');packer=out/'packrom'
run(['g++','-O2',source,'-o',packer]);run([packer,out/'netbench.hex',out/'NETBENCH.UZE',ROOT/'gameinfo.properties'],cwd=ROOT)
uze=(out/'NETBENCH.UZE').read_bytes();payload=(ROOT/'protocol.txt').read_bytes()
assert len(uze)==61952+len(payload)and uze[61952:]==payload
size=int.from_bytes(uze[8:12],'little');assert uze[512+size:61952]==b'\xff'*(61440-size)
report=dict(config=config,host=host,port=a.port,output=str(out/'NETBENCH.UZE'),single_padded_uze=True,dependency_bytes=len(payload),
    sha256={name:hashlib.sha256((out/name).read_bytes()).hexdigest()for name in ('NETBENCH.UZE','netbench.elf')},
    sources={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest()for name in ('main.c','protocol.h','crc_table.h','protocol.txt','gameinfo.properties','build.py')})
(out/'build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
