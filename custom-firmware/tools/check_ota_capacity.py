"""Measure two-slot OTA capacity with the pinned SDK's actual partition parser.

Does not change a checkout, partition table or installed device. This is a
capacity bound, not proof that an arbitrary proposed layout boots on hardware.
"""
import argparse
import importlib.util
import json
from pathlib import Path


def capacity(app_bytes, custom_offset=0xE0000, custom_size=0x20000, alignment=4096):
    start=0x10000
    flash=0x100000
    if custom_offset+custom_size!=flash:
        raise ValueError('The customization area must end at 1 MiB')
    choices=((min(second-start,custom_offset-second),second)
             for second in range(start+alignment,custom_offset,alignment))
    slot,second=max(choices)
    return dict(application_bytes=app_bytes, flash_bytes=flash,
        app_start=start, second_app_start=second, customization_offset=custom_offset,
        customization_bytes=custom_size, max_equal_ota_slot_bytes=slot,
        bytes_over_slot=max(0,app_bytes-slot), fits=app_bytes<=slot)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--checkout',type=Path,required=True)
    p.add_argument('--report',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True)
    args=p.parse_args()
    module=args.checkout/'esp-idf/components/partition_table/gen_esp32part.py'
    spec=importlib.util.spec_from_file_location('sdk_partitions',module)
    parser=importlib.util.module_from_spec(spec);spec.loader.exec_module(parser)
    app=json.loads(args.report.read_text())['app_bytes']
    result=capacity(app,alignment=parser.PartitionDefinition.ALIGNMENT[parser.APP_TYPE])
    table=parser.PartitionTable.from_csv(
        'otadata,data,ota,0x9000,8K\nnvs,data,nvs,0xB000,20K\n'+
        f'ota_0,app,ota_0,0x10000,{hex(result["max_equal_ota_slot_bytes"])}\n'+
        f'ota_1,app,ota_1,{hex(result["second_app_start"])},{hex(result["max_equal_ota_slot_bytes"])}\n'+
        'at_customize,0x40,0,0xE0000,128K\n')
    table.verify()
    result['sdk_partition_parser_validated']=True
    result['hypothetical_64k_credentials']=capacity(app,0xF0000,0x10000)
    result['hypothetical_32k_credentials']=capacity(app,0xF8000,0x8000)
    result['credential_relocation_built']=False
    result['hardware_tested']=False
    args.output.write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))


if __name__=='__main__':main()
