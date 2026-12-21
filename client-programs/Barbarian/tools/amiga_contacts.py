"""Share existing contact routing; independently retain the expanded oracle.

Standing/crouch/guard/attack roll rules follow original selector tables.
Neutral ordinary weapons are gated; remaining routing and counters match frozen C.
"""
import re

def attack_roll_model(p,outgoing=False):
    """Expanded independent rules; production uses a packed phase table."""
    ref='reftempsB' if p=='B' else 'reftemps'
    previous=int(not outgoing)
    return f"""
    u8 attackRoll=(u8)(joueur{p}-46)<16;
    u8 attackRule=2;
    u16 attackAge=(u16)(temps-{ref}-{previous});
    if(attackRoll && (u8)sprite{p}>=4){{
        switch(joueur{p}&~1){{
        case 46: attackRule=attackAge>=7 && attackAge<21?2:0;break;
        case 48: attackRule=attackAge<7 || (attackAge>=28 && attackAge<35)?2:attackAge<21?1:0;break;
        case 50: case 60: attackRule=attackAge<35?2:0;break;
        case 52: attackRule=attackAge<28?2:0;break;
        case 54: attackRule=attackAge>=7 && attackAge<14?3:attackAge>=21 && attackAge<28?2:0;break;
        case 56: attackRule=attackAge<7 || (attackAge>=14 && attackAge<21)?2:attackAge<14?1:0;break;
        case 58: attackRule=attackAge<35 || (attackAge>=42 && attackAge<49)?2:0;break;
        }}
    }}
    """

def restore_contacts(text,compact=False):
    for p in 'AB':
        anchor=re.search(rf'//[^\n]*degats sur joueur{p}[^\n]*\n',text)
        if not anchor:continue
        first=re.search(r'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*sens\s*==\s*6\s*\)',text[anchor.end():])
        if not first:raise ValueError(('contact start',p))
        start=anchor.end()+first.start()
        last=re.search(rf'if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*{p}occupe\s*==\s*1\s*\)',text[start:])
        if not last:raise ValueError(('contact end',p))
        end=start+last.start();old=text[start:end];b=int(p=='B');other='A' if b else 'B';tag=24 if b else 26
        old=re.sub(rf'(xAtt{other}\s*(?:>=|<=)\s*xG{p}\s*&&\s*yAtt{other}\s*==\s*yG{p})',r'\1 && !guardKick',old)
        for m in (0,1):
            pattern=rf'(if\s*\(\s*GOTOU\s*==\s*0\s*&&\s*joueur{p}\s*==\s*{43+2*m}\s*\)\s*\{{\s*)joueur{p}\s*=\s*76'
            old,n=re.subn(pattern,lambda match:match[1]+f'joueur{p} = (joueur{other}=={50+m}?{68+2*m}:76)',old)
            if n!=1:raise ValueError(('middle guard leg branch',p,m,n))
        old=re.sub(rf'(xAtt{other})\s*(>=|<=)\s*(x[FTMG]{p})',
            lambda m:f'(edgeAttack ? {m[1]} {">" if m[2]==">=" else "<"} {m[3]} : {m[0]})',old)
        if compact:
            new=f'if(GOTOU==0){{ u8 contact=BarbarianContact(g,{b}); if(contact){{if(!(contact&64))BarbarianClashSound(g);joueur{p}=contact;GOTOU={tag};}} }}\n'
        else:
            old=re.sub(rf'\bxAtt{other}\b','contactWeapon',old)
            # Literal per-actor model. It keeps every original non-roll branch.
            new=f'''{{
            {attack_roll_model(p)}
            u8 rollImmune=sprite{p}==17 && (joueur{p}==42 || joueur{p}==44 ||
                ((joueur{p}==28 || joueur{p}==31) && protegeD{p}==2));
            u8 rollRange=(u8)sprite{p}<4 ||
                ((u8)(joueur{p}-26)<6 && (sprite{p}==9 || sprite{p}==10)) ||
                ((u8)(joueur{p}-38)<4 && (sprite{p}==6 || sprite{p}==17)) ||
                ((joueur{p}==43 || joueur{p}==45) && sprite{p}==18);
            if(GOTOU==0 && (rollImmune || rollRange || attackRoll) && (joueur{other}==32 || joueur{other}==34)){{
                if(!rollImmune && attackRule && (attackRule!=1 || sprite{other}==12) && (sens==6 || sens==9)){{
                    u8 right=({b}==(sens==9));
                    s16 gap=right?x{other}-x{p}:x{p}-x{other};
                    if((u8)(sprite{other}-12)<3 && (u16)gap<=(attackRule==3 || sprite{other}==13) &&
                            xAtt{other}==(s8)(x{other}+(right?-1:5))){{
                        positionSANG=yG{p};joueur{p}=72+2*(sens==9);GOTOU={tag};
                    }}
                }}
            }}else{{
            u8 neutralAttack=(u8)(joueur{other}-46)<16 &&
                xAtt{other}==(s8)(x{other}+(({b}==(sens==9))?4:0));
            u8 edgeAttack=((u8)sprite{p}<4 && (u8)(joueur{other}-46)<16 &&
                (joueur{other}<56 || joueur{other}>59)) ||
                ((sprite{p}==6 || sprite{p}==18) && (joueur{other}==60 || joueur{other}==61));
            u8 duckUpper=(u8)yAtt{other}<18 &&
                (sprite{p}==10 || sprite{p}==24 || sprite{p}==25 ||
                 (sprite{p}==17 && (u8)(joueur{other}-56)<2));
            u8 guardKick=joueur{p}==43+2*(sens==9) && joueur{other}==54+(sens==9);
            s16 guardGap=({b}==(sens==9))?x{other}-x{p}:x{p}-x{other};
            u8 overhead=sprite{p}==17 && joueur{other}==60+(sens==9) && (u8)yAtt{other}<18;
            u8 highPrep=joueur{p}==38 || joueur{p}==40,highHeld=joueur{p}==39 || joueur{p}==41;
            s8 contactWeapon=xAtt{other};
            u8 originalDecap=joueur{other}==58+(sens==9) && yAtt{other}==16;
            if(originalDecap)contactWeapon=(s8)(contactWeapon+
                ((sprite{p}==6)-(sprite{p}==18))*(({b}==(sens==9))?1:-1));
            if((sprite{p}==6 || sprite{p}==17 || sprite{p}==18) &&
                    (u8)(joueur{other}-46)<10 && (joueur{other}&1)==(sens==9)){{
                int shrink=0;
                int firstGuard=sprite{p}==6,heldHigh=sprite{p}==17 && joueur{p}==39+2*(sens==9);
                switch(joueur{other}&254){{
                case 46:shrink=sprite{p}!=18 && !heldHigh;break;
                case 48:shrink=sprite{p}!=18;break;
                case 50:shrink=sprite{p}==18?0:(!firstGuard&&!heldHigh?2:1);break;
                case 52:shrink=!(firstGuard && sprite{other}==29);break;
                case 54:shrink=1;break;
                }}
                contactWeapon=(s8)(contactWeapon+shrink*(({b}==(sens==9))?1:-1));
            }}
            u8 decapEdge=(u8)(({b}==(sens==9))?xAtt{other}-x{p}-4:x{p}-xAtt{other});
            u8 decapSound=originalDecap && sprite{p}==17 && joueur{p}!=39+2*(sens==9) &&
                (decapEdge==0 || decapEdge==1) && (sens==6 || sens==9) &&
                (({b}==(sens==9))?x{p}<x{other}:x{p}>x{other});
            if(!neutralAttack && !duckUpper && (!overhead || ((highPrep || highHeld) && guardGap>=5 && guardGap<=7))){{
                if(decapSound){{if(joueur{p}){{if(!(joueur{p}&64))BarbarianClashSound(g);GOTOU={tag};}}}}
                else if(overhead && highPrep){{BarbarianClashSound(g);GOTOU={tag};}}
                else{{ {old} }}
            }}
            }} }}\n'''
        text=text[:start]+new+text[end:]
    return text
