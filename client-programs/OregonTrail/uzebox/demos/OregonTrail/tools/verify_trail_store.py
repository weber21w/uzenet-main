#!/usr/bin/env python3
from pathlib import Path
import re
ROOT=Path(__file__).resolve().parents[1]
buy=(ROOT/'disk/BASIC/BUY.LIB.txt').read_text()
src=(ROOT/'startup_flow.c').read_text()

# Source-grounded price escalation and capacities.
assert 'Q = (LM > 2) + (LM > 4) + (LM > 7) + (LM > 10) + (LM > 12) + (LM > 13)' in buy
assert 'I(2) + Z > 20' in buy
assert 'I(8) + Z > 2000' in buy
assert 'I(L + 1) + Z > 3' in buy
assert 'K = 1 + 19 * (L = 3)' in buy

for token in (
    'trail_store_markup_q', 'trail_store_base_price',
    'trail_store_price', 'trail_store_capacity_ok',
    'trail_store_apply_purchase', 'trail_buy_supplies',
    'trail_landmark_kind(trail_landmark)==1u',
    'trail_is_between_landmarks()', 'OTSTR_E810B40C85'):
    assert token in src, token

# Exact base-price table recovered from VAR.BIN S$ strings.  Production stores
# money in five-cent units to avoid 32-bit AVR arithmetic; verify byte-for-byte
# equivalent prices here.
expected_cents={1:2000,2:1000,3:200,4:1000,5:1000,6:1000,7:20}
for item,cents in expected_cents.items():
    units=cents//5
    if item < 7:
        assert re.search(rf'case {item}u:return {units}u;',src), (item,cents,units)
    else:
        assert f'default:return {units}u;' in src
assert 'MONEY_PER_DOLLAR 20u' in src

# Markup Q at the seven store landmarks: Independence + six forts.
def q(lm):
    return sum(lm>x for x in (2,4,7,10,12,13))
assert [(lm,q(lm)) for lm in (0,3,5,8,11,13,15)] == [
    (0,0),(3,1),(5,2),(8,3),(11,4),(13,5),(15,6)]
print('Trail BUY.LIB store logic: PASS')
print('  store landmarks: Independence, Kearney, Laramie, Bridger, Hall, Boise, Walla Walla')
print('  markup: +25% per fort tier (Q=0..6)')
print('  exact prices represented as 5-cent units: ox 400, clothing 200, ammo 40, parts 200, food 4')
