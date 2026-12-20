"""Extract the original time-expiry and ending captions, retaining glyph bytes."""
import json


def extract_time_expiry_data(rom):
    files={};records=[]
    for name,start,end in (('time-over',0xefd4,0xefde),('the-end',0xefde,0xefe6)):
        value=rom.prg[start-0x8000:end-0x8000]
        assert value[-1]==0x80 and 0x80 not in value[:-1]
        files[f'time-expiry/{name}.bin']=value
        records.append({'name':name,'source':start,'rom_file_offset':16+start-0x8000,
            'end_exclusive':end,'glyph_bytes':list(value),'terminator':0x80})
    files['time-expiry/metadata.json']=(json.dumps({'records':records,
        'conversion':'Unmodified original service-14 glyph bytes, including space/special glyph codes.',
        'runtime_storage':'Original PRG in the single appended UZE payload; typed files are intermediate outputs.'},indent=2)+'\n').encode()
    return files,{'typed_bytes':18,'captions':2}
