from pathlib import Path
R=Path(__file__).resolve().parents[1]
g=(R/'gui.h').read_text(); e=(R/'engine.h').read_text(); b=(R/'bootfs.c').read_text()
for s in ('THANK YOU FORUM MEMBERS','FOR ENCOURAGING ON THIS','SMALL BUT GREAT COMMUNITY','LONG LIVE UZEBOX','IntroBegin','DrawIntroText','IntroPrint','IntroGlyphIndex'):
    assert s not in g+e, s
assert 'if(!resume) FadeOut(3,true);' not in e
assert 'if(DDRC!=0) return 0;' in b
print('PASS: MAP0 cold preload has no intro/read-delay path; black fast loading is restored')
