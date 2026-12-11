"""Same bounded endpoint search and scoring as bots.h; three heuristic levels."""
def choose_move(board,p,level,seed,last=(255,255)):
    # Imported lazily to keep geometry and rules in one authoritative module.
    from checkers_engine import COORDS,camp,target,neighbor,path_legal
    def distance(a,z):
        q=COORDS[a][0]-COORDS[z][0];r=COORDS[a][1]-COORDS[z][1]
        return (abs(q)+abs(r)+abs(q+r))//2
    tip=next(i for i in range(121) if camp(i)==target(p) and sum(neighbor(i,d) is not None for d in range(6))==2)
    in_goal=sum(v==p and camp(i)==target(p) for i,v in enumerate(board))
    best=-32767;result=None
    for src in range(121):
        if board[src]!=p:continue
        parents={src:src};queue=[src]
        for a in queue:
            for d in range(6):
                mid=neighbor(a,d);z=neighbor(mid,d) if mid is not None else None
                if (z is not None and z!=src and not board[z] and board[mid] and mid!=src and z not in parents
                        and not (camp(a)==target(p) and camp(z)!=target(p))):parents[z]=a;queue.append(z)
        goals=[i for i in range(121) if camp(i)==target(p) and (board[i]!=p or i==src)]
        def empty_distance(a):return min((distance(a,i) for i in goals),default=99)
        for z in range(121):
            if z!=src and z in parents:
                path=[z]
                while path[-1]!=src:path.append(parents[path[-1]])
                path.reverse()
            else:path=[src,z]
            if not path_legal(board,p,path):continue
            seed=(seed*109+89)&65535;progress=distance(src,tip)-distance(z,tip);score=seed&1023
            if level:
                score=progress*128+(16 if camp(z)==target(p) else 0)+(seed&31)
                if src==last[1] and z==last[0]:score-=512 if level==2 else 64
                if level==2:
                    score+=(empty_distance(src)-empty_distance(z))*48
                    score+=progress*(distance(src,tip)+8)*4
                    if camp(src)!=target(p) and camp(z)==target(p):score+=180
                    if camp(src)==p and camp(z)!=p:score+=20
                    score+=min(len(path),6)*6
            if in_goal==9 and camp(src)!=target(p) and camp(z)==target(p):score=30000
            if score>best:best=score;result=path
    return result,seed
