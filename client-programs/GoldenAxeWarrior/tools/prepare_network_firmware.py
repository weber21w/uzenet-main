"""Prepare the required LIVE reconnect fix without modifying shared firmware.

Writes patched test sources under default/.build and a reviewable unified
patch under network/. Apply that patch to the ESP firmware before deploying
this game. The public Room service and wire protocol are unchanged.
"""
import difflib
from pathlib import Path
from build import ROOT,BUILD

def prepare():
    base=Path('C:/uzenet-master/custom-firmware')
    output=BUILD/'network-test/firmware';output.mkdir(parents=True,exist_ok=True)
    changes={
        'un_client.c':[
            ('if(epoch!=c->lobby.epoch){\n                memset(c->live.sequence',
             '''if(epoch!=c->lobby.epoch){
                /* LIVE has replaceable participants. Reliable messages must
                 * not inherit a previous occupant's per-peer IDs or cursors. */
                for(unsigned peer=0;peer<4;peer++)if(peer!=c->peer)ud_reset_peer(c,peer);
                c->oob.pending=0;c->oob.uploaded=c->oob.total;
                memset(c->live.sequence''')],
        'un_endpoint.c':[
            ('if(!e->configured || c->state!=UC_READY || c->protocol==UR_PROFILE_LIVE)return;',
             '''if(!e->configured || c->state!=UC_READY)return;
    if(c->protocol==UR_PROFILE_LIVE){
        if(e->snapshot_epoch!=c->lobby.epoch){
            e->snapshot_epoch=c->lobby.epoch;
            e->chat_writing=0;e->read_peer=4;e->read_offset=e->read_count=0;
        }
        return;
    }'''),
            ('static const uint8_t info[]={5,255,US_NAME_MAX,US_CHECK_SLOTS,8};',
             'static const uint8_t info[]={6,255,US_NAME_MAX,US_CHECK_SLOTS,8};')]
    }
    patch=[]
    for name,replacements in changes.items():
        original=(base/'src'/name).read_text();text=original
        for before,after in replacements:
            if text.count(before)!=1:raise RuntimeError(f'Firmware source changed; review {name} before applying reconnect fix')
            text=text.replace(before,after)
        (output/name).write_text(text)
        patch.extend(difflib.unified_diff(original.splitlines(True),text.splitlines(True),
                     fromfile='a/src/'+name,tofile='b/src/'+name))
    (ROOT/'network/uzenet-live-reconnect.patch').write_text(''.join(patch))
    return output

if __name__=='__main__':print(prepare())
