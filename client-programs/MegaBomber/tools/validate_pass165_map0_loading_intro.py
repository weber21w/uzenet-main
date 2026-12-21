from pathlib import Path
R=Path(__file__).resolve().parents[1]
g=(R/'gui.h').read_text()
e=(R/'engine.h').read_text()
m=(R/'main.c').read_text()
b=(R/'bootfs.c').read_text()
for text in (
    'THANK YOU FORUM MEMBERS',
    'FOR ENCOURAGING ON THIS',
    '2009-2026!',
    'SMALL BUT GREAT COMMUNITY',
    'LONG LIVE UZEBOX!',
):
    assert text in g, text
assert '#if MAP == 0\n/* Cold-boot acknowledgement screen.' in g
assert 'static void IntroBegin(void)' in g
assert 'ClearVram();' in g
assert 'FadeIn(3,false);' in g
assert 'DrawIntroText();' in g
assert 'if(!resume) IntroBegin();' in e
assert e.index('if(!resume) IntroBegin();') < e.index('u8 preview_init_ok=PreviewStreamInit();')
assert 'if(!resume) FadeOut(3,true);' in e
assert e.index('MbAdpcmInit(resume_adpcm_cache,resume);') < e.index('if(!resume) FadeOut(3,true);')
assert 'Intro();' not in m
assert 'if(DDRC!=0) return 0;' in b
# 32 built-in RAM glyphs + exactly four missing characters used by the copy.
for sym in ('INTRO_GLYPH_6','INTRO_GLYPH_9','INTRO_GLYPH_DASH','INTRO_GLYPH_BANG'):
    assert sym in g
print('PASS: cold MAP0 shows the acknowledgement during persistent loading; child/resume ROMs skip it')
