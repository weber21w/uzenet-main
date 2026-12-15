"""Verify current firmware's lobby channel filter without editing shared sources."""
from pathlib import Path
import hashlib,json,subprocess,tempfile
root=Path(__file__).resolve().parents[1];firmware=(root/'../../custom-firmware').resolve();out=root/'tests/build/features72-endpoint';out.mkdir(parents=True,exist_ok=True)
source=firmware/'tests/test_endpoint.c';text=source.read_text();needle='    c.protocol=UR_PROFILE;\n    request(UE_CREDIT'
assert text.count(needle)==1
extra='''    /* Jump'n Bump is owner-snapshot lobby, not Joust's drop-in profile.
     * Its existing 0xce snapshot filter must preserve channel-zero chat. */
    assert(uo_receive(&c,1,2,0,3,chat,58));
    c.oob.peer[1].rx_channel=0;
    ue_tick(&e,&c,58);assert(uo_pending(&c));
    assert(request(UE_CHAT_READ,0,0,58)==22 && rx.data[5]==0);
    assert(request(UE_CHAT_NEXT,0,0,58)==18);
    assert(request(UE_CHAT_NEXT,0,0,58)==3 && !uo_pending(&c));
'''
names=['wire','relay','client','direct','pace','oob','game','endpoint','services'];inputs=[firmware/'src'/('un_'+n+'.c') for n in names]+[source,firmware/'tests/relay_crypto.c']
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();before={str(p.relative_to(firmware)):sha(p) for p in inputs}
with tempfile.TemporaryDirectory(prefix='jnb-chat-endpoint-') as tmp:
    tmp=Path(tmp);test=tmp/'test_endpoint.c';test.write_text(text.replace(needle,extra+needle));exe=tmp/'endpoint'
    subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-I'+str(firmware/'include'),*[str(p) for p in inputs if p!=source],test,'-lcrypto','-o',exe],check=True)
    result=subprocess.check_output([exe],text=True)
assert before=={str(p.relative_to(firmware)):sha(p) for p in inputs}
report={'passed':True,'jumpnbump_protocol':'UR_PROFILE_LOBBY (width flags 0x21)','channel_zero_preserved_until_explicit_NEXT':True,'joust_dropin_patch_required':False,'shared_firmware_unchanged':True,'suite_output':result.strip(),'firmware_source_sha256':before,'test_sha256':sha(Path(__file__))}
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(result.strip());print('PASS lobby channel-zero chat remains pending until READ/NEXT; shared firmware unchanged')
