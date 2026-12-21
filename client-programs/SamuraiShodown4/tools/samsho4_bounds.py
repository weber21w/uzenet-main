"""Losslessly compress even pixel bounds into 14-bit pairs and 1..4 row runs."""
import struct

def encode(rows):
    result=bytearray();pairs=list(zip(rows[::2],rows[1::2]));i=0
    while i<len(pairs):
        left,right=pairs[i]
        assert left%2==right%2==0 and 0<=left<=right<=160
        count=1
        while count<4 and i+count<len(pairs) and pairs[i+count]==(left,right):count+=1
        result+=struct.pack('<H',(left//2)|((right//2)<<7)|((count-1)<<14));i+=count
    return result

def decode(data,height):
    result=bytearray()
    for offset in range(0,len(data),2):
        value=struct.unpack_from('<H',data,offset)[0]
        result.extend(bytes(((value&127)*2,((value>>7)&127)*2))*(1+(value>>14)))
        if len(result)>=height*2:return result[:height*2]
    raise ValueError('Truncated compressed bounds')

def compress(records,bounds,body,compressed=False):
    records=bytearray(records);result=bytearray();locations={}
    for pose in sorted(body):
        first=pose*14;record=records[first:first+14]
        if not any(record):continue
        height=record[4];block=((height+7)//8)*16;base=struct.unpack_from('<H',record,12)[0]*16
        if compressed:
            offset=struct.unpack_from('<H',bounds,base)[0]
            normal=bytes(decode(bounds[base+2:],height));reverse=bytes(decode(bounds[base+offset:],height))
        else:
            normal=bytes(bounds[base:base+height*2]);reverse=bytes(bounds[base+block:base+block+height*2])
        assert len(normal)==len(reverse)==height*2
        key=(normal,reverse)
        if key not in locations:
            forward=encode(normal);back=encode(reverse);index=len(result)//2
            if index>65535:raise ValueError('Bounds exceed two-byte offset units')
            locations[key]=index
            packed=struct.pack('<H',2+len(forward))+forward+back
            assert decode(packed[2:],height)==normal and decode(packed[2+len(forward):],height)==reverse
            result.extend(packed)
        struct.pack_into('<H',records,first+12,locations[key])
    return records,result
