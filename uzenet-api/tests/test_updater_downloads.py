import io, struct, tempfile
from pathlib import Path
from test_rom_catalog import UzeNetApplication

def main():
    with tempfile.TemporaryDirectory() as tmp:
        root=Path(tmp);published=root/'published';published.mkdir()
        size=442661888
        rec=bytearray(64);rec[:8]=b'ASSET001';struct.pack_into('<III',rec,8,1,0,size);rec[20]=5;rec[22:31]=b'LEVEL.LVL';rec[35:40]=b'Level'
        catalog=b'RUCAT3\0\0'+struct.pack('<H',1)+rec
        (published/'catalog.rum').write_bytes(catalog)
        with (published/'LEVEL.LVL').open('wb') as f:f.seek(size-1);f.write(b'Q')
        (published/'catalog.sqlite').write_bytes(b'private')
        (published/'UNLISTED.DAT').write_bytes(b'private')
        app=UzeNetApplication({'UZENET_DB_PATH':str(root/'accounts.db'),
            'UZENET_DEVICE_PEPPER':'x'*40,'UZENET_SESSION_SECRET':'y'*40,'UZENET_SCRYPT_N':'1024',
            'UZENET_CERT_DOWNLOAD_DIR':str(root/'certs'),'UZENET_ROM_DIR':str(root/'roms'),
            'UZENET_ROM_UPDATER_DIR':str(published)})
        def get(name,range_header='',method='GET',consume=True):
            captured={}
            def start(status,headers):captured.update(status=int(status[:3]),headers=dict(headers))
            body=app({'REQUEST_METHOD':method,'PATH_INFO':'/api/roms/updater/'+name,
                'HTTP_RANGE':range_header,'REMOTE_ADDR':'192.0.2.1','wsgi.input':io.BytesIO()},start)
            return captured,(b''.join(body) if consume else body)
        result,body=get('catalog.rum');assert result['status']==200 and body==catalog
        result,body=get('LEVEL.LVL',f'bytes={size-8}-{size-1}')
        assert result['status']==206 and body==bytes(7)+b'Q'
        assert result['headers']['Content-Range']==f'bytes {size-8}-{size-1}/{size}'
        assert result['headers']['Content-Length']=='8'
        result,body=get('LEVEL.LVL',method='HEAD');assert result['status']==200 and not body
        result,body=get('LEVEL.LVL',consume=False);assert len(next(body))==65536;body.close()
        for bad in ('bytes=0-1,3-4','bytes=-0',f'bytes={size}-','bytes=9-1','bytes='+'9'*100+'-'):
            assert get('LEVEL.LVL',bad)[0]['status']==416
        for name in ('catalog.sqlite','../catalog.sqlite','UNLISTED.DAT'):
            assert get(name)[0]['status']==404
        with app.store.connect() as db:db.execute("INSERT INTO site_settings(key,value) VALUES('public_rom_downloads','0')")
        assert get('catalog.rum')[0]['status']==401
        assert get('LEVEL.LVL','bytes=0-1')[0]['status']==401
        assert get('LEVEL.LVL',method='HEAD')[0]['status']==401
    print('PASS: anonymous updater catalog, 443 MB file ranges, bounded streaming, hidden files, and opt-out authentication')
if __name__=='__main__':main()
