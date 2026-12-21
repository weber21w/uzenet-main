"""Check that incompatible checkpoint manifests fail before state writes."""
import argparse
import copy
import json
from pathlib import Path
import tempfile
import tas_checkpoint as checkpoint

def main():
    parser=argparse.ArgumentParser();parser.add_argument('checkpoint',type=Path);parser.add_argument('firmware',type=Path)
    args=parser.parse_args();original=json.loads(args.checkpoint.read_text())
    cases=[]
    with tempfile.TemporaryDirectory(prefix='guards-',dir=args.checkpoint.parent) as temp:
        path=Path(temp)/'checkpoint.json'
        path.with_suffix('.spi').hardlink_to(args.checkpoint.with_suffix('.spi').resolve())
        for kind in ('format','reference_sha256','spi_sha256','firmware_sha256','assets','player_count'):
            record=copy.deepcopy(original)
            if kind=='player_count':
                next(f for f in record['fields'] if f['name']=='player_count')['value']='02'
            else:
                record[kind]=0 if kind=='format' else {} if kind=='assets' else 'incorrect'
            path.write_text(json.dumps(record))
            try:checkpoint.validate(path,args.firmware,original['reference_sha256'])
            except AssertionError:cases.append(kind)
            else:raise AssertionError(('accepted incompatible checkpoint',kind))
        record=copy.deepcopy(original);record['firmware_sha256']='different-build'
        path.write_text(json.dumps(record))
        checkpoint.validate(path,args.firmware,original['reference_sha256'],allow_migration=True)
        cases.append('migration_requires_explicit_opt_in')
        class NoWrites:
            def command(self,*args):raise RuntimeError('State written before schema validation')
        schema=[(f['name'],0,f['size']) for f in original['fields']]
        schema[-1]=(schema[-1][0],0,schema[-1][2]+1)
        try:checkpoint.restore(NoWrites(),original,b'',schema)
        except AssertionError:cases.append('schema_checked_before_writes')
        else:raise AssertionError('accepted incompatible field schema')
    print(json.dumps(dict(passed=True,cases=cases),indent=2))

if __name__=='__main__':main()
