"""Translate fixture opponents into the game's single-player match indices."""
import json
from pathlib import Path
R=Path(__file__).resolve().parents[1]
NAMES=[f.get('key',f['name'].lower())for f in json.loads((R/'assets/fighters.json').read_text())]
def order(player,mode=0):
    result=[1,2,0,*range(3,18)]
    if not mode:
        proof=json.loads((R/'assets/resources/combat/campaign-order.json').read_text())
        final=next((NAMES.index(c['final_opponent'])for c in proof['cases']if c['player']==NAMES[player]),None)
        if final is not None:result.remove(final);result.append(final)
    return result
def opponent_index(player,opponent,mode=0):return order(player,mode).index(opponent)
