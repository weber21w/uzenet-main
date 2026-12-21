"""Reproduce the real sign interaction encountered by the controller route."""
import hashlib,json
from pathlib import Path
from check_tail_chain import Api,run_fixture
ROOT=Path(__file__).resolve().parents[1]
def main():
    images=[ROOT/'default'/n for n in ('chain-overworld','chain-tail')]
    h=hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()
    Api.bowwow_sign_fixture=True
    report=run_fixture(images,False,bowwow_fixture=True);report['rom_sha256']=h
    assert hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()==h
    (images[0]/'sign-timing-results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
