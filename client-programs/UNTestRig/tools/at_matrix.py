"""Run a bounded AT baud or controlled TCP capture matrix sequentially."""
from pathlib import Path
import argparse,subprocess,sys,json
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('host');p.add_argument('--output',type=Path,required=True)
p.add_argument('--samples',type=int,default=8);p.add_argument('--baud',type=int,nargs='+',default=[9600,57600,115200,223722],choices=[9600,57600,115200,223722,230400])
p.add_argument('--sleep',type=int,nargs='+',default=[0,1],choices=[0,1,3])
p.add_argument('--echo',type=int,choices=[0,1],default=0)
p.add_argument('--command',action='append',help='repeat for specific commands; default replies fit the AVR workspace')
p.add_argument('--tcp-host');p.add_argument('--tcp-ports',type=int,nargs='+',default=[33334,33335])
a=p.parse_args()
if a.tcp_host and a.command:p.error('--tcp-host and --command are separate matrix modes')
a.output.mkdir(parents=True,exist_ok=True)
tool=Path(__file__).with_name('at_profile.py');completed=[]
for baud in ([115200] if a.tcp_host else a.baud):
    commands=([f'AT+CIPSTART=0,"TCP","{a.tcp_host}",{port}' for port in a.tcp_ports]
              if a.tcp_host else a.command or ['AT','AT+UART_CUR?','AT+SLEEP?'])
    for i,command in enumerate(commands):
        folder=a.output/f'baud{baud}-command{i}'
        subprocess.run([sys.executable,str(tool),a.host,'--output',str(folder),'--samples',str(a.samples),'--echo',str(a.echo),
            '--baud',str(baud),'--sleep',*[str(s) for s in a.sleep],'--command',command],check=True)
        completed.append(dict(baud=baud,command=command,echo=a.echo,sleep=a.sleep,directory=str(folder)))
        (a.output/'matrix.json').write_text(json.dumps(completed,indent=2)+'\n')
