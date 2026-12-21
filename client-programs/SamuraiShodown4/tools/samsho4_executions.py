"""Controller setups and identity checks for the original Slash No Contest scripts."""
# A/B/C are the arcade's light/medium/strong slash buttons. These setups
# were observed entering 0x2e1, then accepting down, down, up, forward,
# forward+C. Strong slashes do not enable No Contest for every fighter.
EXECUTION_SETUPS={
    'haohmaru':('C',True),'genjuro':('C',True),'kazuki':('C',True),
    'jubei':('C',True),'sogetsu':('C',True),'kyoshiro':('A',True),
    'ukyo':('A',True),'shizumaru':('C',True),'charlotte':('A',True),
    'gaira':('C',False),'hanzo':('C',True),
}


def execution_setup(attacker,defender):
    button,far=EXECUTION_SETUPS[attacker]
    # These opponents take the far strong slash as a launch rather than the
    # finish-ready torso reaction; use the verified far light/medium slash.
    if attacker in ('jubei','hanzo') and defender in ('kazuki','jubei','shizumaru','hanzo'):
        button='B' if attacker=='jubei' and defender=='shizumaru' else 'A'
        far=True
    return button,far


def capture_directory(root,attacker,defender):
    return root/'no-contest'/defender if attacker=='haohmaru' else root/'execution-reactions'/attacker/defender


def inspect_capture(directory,attacker,defender):
    from samsho4_combat import trace,word,action,MOVES
    rows=trace(directory,1)[1]
    death=next(n for o,n in zip(rows,rows[1:]) if n[0]>700 and o[1]>0 and n[1]==0)
    begin=next(t for t,_,a,b in rows if t>death[0] and action(a)==0x2ec)
    end=next(t for t,_,a,b in rows if t>begin and action(a)==0x8a)
    for t,_,a,b in rows:
        if death[0]<=t<end and (word(a,0x1e)!=attacker or word(b,0x1e)!=defender):
            raise ValueError(f'Wrong arcade identities in {directory}: {t}')
    if action(death[3])!=0x2e1:raise ValueError(f'No original finish-ready stance: {directory}')
    return dict(death=death[0],begin=begin,end=end,move=MOVES.index(action(death[2])),
                victim_states=sorted({action(b) for t,_,a,b in rows if begin<=t<end}))
