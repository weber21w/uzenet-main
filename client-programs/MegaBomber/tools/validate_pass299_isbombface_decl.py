from pathlib import Path
root=Path(__file__).resolve().parents[1]
e=(root/'engine.h').read_text()
l=(root/'logic.h').read_text()
pos_decl=e.index('static inline bool IsBombFace(u8 t,u8 dir);')
pos_input=e.index('#include "input.h"')
assert pos_decl < pos_input
assert 'static inline bool IsBombFace(u8 t,u8 dir){' in l
print('pass299 IsBombFace forward-declaration validation: OK')
