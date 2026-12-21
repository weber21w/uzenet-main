"""Recover final opponents from the original final-dialogue speaker table."""
import hashlib,json,struct
from pathlib import Path
R=Path(__file__).resolve().parents[1]
original=['ryu','ken','akuma','charlie','chun-li','adon','sodom','guy','birdie','rose','m-bison','sagat','dan','sakura','rolento','dhalsim','zangief','gen']
def generate():
    rom=(R/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
    roster=json.loads((R/'assets/fighters.json').read_text())
    names=[f.get('key',f['name'].lower())for f in roster]
    omitted={'gen','rose','sodom','rolento'};targets=[255]*18;cases=[]
    table=struct.unpack_from('<H',rom,0x17c4)[0]
    for i,name in enumerate(original):
        if name in omitted:continue
        script=struct.unpack_from('<H',rom,table+i*2)[0]
        peer=next(original[v]for v in rom[script:script+4]if v!=255 and original[v]!=name)
        target=peer
        # Gen is intentionally absent. Preserve Akuma's implemented original
        # rival rather than introducing the excluded fighter or new dialogue.
        if peer in omitted:
            assert name=='akuma'and peer=='gen';target='ryu'
        targets[names.index(name)]=names.index(target)
        cases.append(dict(player=name,original_final=peer,final_opponent=target,
                          speaker_table=script,intentional_omission_fallback=target!=peer))
    (R/'fifo_display/campaign_order.h').write_text('/* Generated from original final-dialogue speaker tables. */\n'
        '#define SFA2_CAMPAIGN_FINALS '+','.join(map(str,targets))+'\n')
    report=dict(source_rom_sha256=hashlib.sha256(rom).hexdigest(),cases=cases,
        ordering='Preserve existing campaign order; reserve final opponent until the last match',omitted=sorted(omitted))
    (R/'assets/resources/combat/campaign-order.json').write_text(json.dumps(report,indent=2)+'\n')
    return targets
if __name__=='__main__':print(generate())
