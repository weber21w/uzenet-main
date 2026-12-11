"""Backgammon protocol 9 for the existing UzeNet Room tunnel 8 sidecar.

Transport-independent authority for the shared HTTP game service and tests.
"""
import copy
import secrets
import struct
import time

VERSION = 9
WAIT, ROLL, MOVE, DOUBLE, WON, LEFT = range(6)
STATE, THROW, TURN, OFFER, LEAVE, ACCEPT, DROP, REMATCH = range(1, 9)


class Rules:
    def __init__(self):
        self.board = [[0]*26 for _ in range(2)]
        for p,n in ((24,2),(13,5),(8,3),(6,5)): self.board[0][p]=n
        for p,n in ((1,2),(12,5),(17,3),(19,5)): self.board[1][p]=n
        self.turn=0; self.dice=[1,2]; self.remaining=[0,0]

    def roll(self, a, b):
        self.dice=[a,b]; self.remaining=[2,2] if a==b else [1,1]

    def distance(self, player, point):
        return 25 if point==25 else (25-point if player else point)

    def candidates(self):
        t=self.turn
        for die in range(2):
            if not self.remaining[die] or (die and self.dice[0]==self.dice[1] and self.remaining[0]): continue
            sources=[25] if self.board[t][25] else range(1,25)
            for src in sources:
                if not self.board[t][src]: continue
                dest=(self.dice[die] if t else 25-self.dice[die]) if src==25 else src+(self.dice[die] if t else -self.dice[die])
                if not 1<=dest<=24:
                    far=max((self.distance(t,p) for p in range(1,26) if self.board[t][p]),default=0)
                    if far>6 or (self.dice[die]>self.distance(t,src) and self.distance(t,src)!=far): continue
                    dest=0
                if dest and self.board[t^1][dest]>1: continue
                yield src,dest,die,int(bool(dest and self.board[t^1][dest]==1))

    def apply(self,m,undo=False):
        src,dest,die,hit=m; t=self.turn; d=-1 if undo else 1
        self.board[t][src]-=d; self.board[t][dest]+=d; self.remaining[die]-=d
        if hit: self.board[t^1][dest]-=d; self.board[t^1][25]+=d

    def maximum(self):
        total=sum(self.remaining)
        if not total or self.board[self.turn][0]==15: return total
        best=0
        for m in self.candidates():
            self.apply(m); uses=1+self.maximum(); self.apply(m,True)
            best=max(best,uses)
            if best==total: break
        return best

    def legal(self):
        if self.board[self.turn][0]==15: return []
        best=self.maximum(); result=[]
        if not best: return result
        for m in self.candidates():
            self.apply(m); uses=1+self.maximum(); self.apply(m,True)
            if uses==best: result.append(m)
        if best==1 and all(self.remaining) and self.dice[0]!=self.dice[1]:
            high=max(self.dice[m[2]] for m in result)
            result=[m for m in result if self.dice[m[2]]==high]
        return result

    def result(self):
        t=self.turn
        if self.board[t][0]!=15: return 0
        if self.board[t^1][0]: return 1
        if self.board[t^1][25] or any(self.board[t^1][p] for p in range(1,25) if self.distance(t,p)<=6): return 3
        return 2

    def pips(self,player):
        return sum(self.board[player][p]*self.distance(player,p) for p in range(1,26))


class Table(Rules):
    def __init__(self):
        super().__init__()
        self.players=[None,None]; self.phase=WAIT; self.cube=1; self.owner=2
        self.winner=255; self.multiplier=0; self.ready=0; self.revision=0; self.scores=[0,0]

    def bump(self): self.revision=(self.revision+1)&65535

    def start(self, die):
        Rules.__init__(self)
        a,b=die(),die()
        while a==b: a,b=die(),die()
        self.turn=int(b>a); self.roll(a,b); self.phase=MOVE
        self.cube=1; self.owner=2; self.winner=255; self.multiplier=self.ready=0
        self.bump()

    def win(self,player,multiplier,phase=WON):
        self.winner=player; self.turn=player; self.multiplier=multiplier; self.phase=phase
        self.scores[player]=min(65535,self.scores[player]+self.cube*multiplier)
        self.bump()

    def play_turn(self, moves):
        trial=copy.deepcopy(self)
        for src,dest,die in moves:
            move=next((m for m in trial.legal() if m[:3]==(src,dest,die)),None)
            if move is None: raise ValueError('Illegal move')
            trial.apply(move)
        result=trial.result()
        if not result and trial.legal(): raise ValueError('Unused legal dice')
        self.board=trial.board; self.remaining=trial.remaining
        if result: self.win(self.turn,result)
        else:
            self.turn^=1; self.remaining=[0,0]; self.phase=ROLL; self.bump()

    def bot(self,die):
        # Online practice tables use the same authoritative rules as humans.
        if self.phase==DOUBLE:
            if self.pips(1)>self.pips(0)+35: self.win(0,1); return
            self.cube*=2; self.owner=1; self.phase=ROLL; self.bump()
        if self.turn!=1 or self.phase not in (ROLL,MOVE): return
        if self.phase==ROLL: self.roll(die(),die()); self.phase=MOVE
        while True:
            legal=self.legal()
            if not legal: break
            m=max(legal,key=lambda m:100*(m[1]==0)+30*m[3]+20*(m[0]==25)+self.dice[m[2]])
            self.apply(m)
        result=self.result()
        if result: self.win(1,result)
        else: self.turn=0; self.remaining=[0,0]; self.phase=ROLL; self.bump()

    def snapshot(self,player):
        return bytes([self.phase,player,self.turn,self.winner,self.multiplier,self.cube,self.owner,self.ready,
                      sum(1<<i for i,p in enumerate(self.players) if p)])+struct.pack('<H',self.revision)+bytes(self.dice+self.remaining)+struct.pack('<HH',*self.scores)+bytes(self.board[0]+self.board[1])


class BackgammonAdapter:
    def __init__(self, clock=time.monotonic, die=None):
        self.clock=clock; self.die=die or (lambda: secrets.randbelow(6)+1)
        self.tables=[Table() for _ in range(16)]; self.clients={}; self.seen={}

    def remove(self,key):
        self.seen.pop(key,None)
        for n,t in enumerate(self.tables):
            if key not in t.players: continue
            player=t.players.index(key); t.players[player]=None; t.ready=0
            if not any(p for p in t.players if not isinstance(p,str)): self.tables[n]=Table()
            elif t.phase in (ROLL,MOVE,DOUBLE): t.win(player^1,1,LEFT)
            elif t.phase==WON: t.phase=LEFT; t.bump()
            else: t.bump()

    def handle(self,uid,request):
        if len(request)!=20 or request[0]!=VERSION or request[2]>3: return []
        _,seq,seat,op,number,lo,hi,count,*args=request
        key=(uid,seat); now=self.clock(); revision=lo|(hi<<8)
        for old,seen in list(self.seen.items()):
            if now-seen>120: self.remove(old)
        self.clients={k:v for k,v in self.clients.items() if now-v[0]<120}
        prior=self.clients.get(key)
        if prior and prior[1]==request:
            if key in self.seen: self.seen[key]=now
            return prior[2]
        status,data=0,b''
        try:
            if number>=16 or op not in range(1,9) or count>4: raise ValueError('Bad request')
            if op!=TURN and (count or any(args)): raise ValueError('Unexpected arguments')
            if op==TURN and any(args[count*3:]): raise ValueError('Unexpected moves')
            if prior and now-prior[0]<.2: raise ValueError('Rate limit')
            if key not in self.clients and len(self.clients)>=128: raise ValueError('Capacity')
            t=self.tables[number]
            current=next((i for i,v in enumerate(self.tables) if key in v.players),None)
            if current is not None and current!=number: raise ValueError('Leave first')
            if op==LEAVE: self.remove(key)
            else:
                if key not in t.players:
                    if op!=STATE or t.phase!=WAIT or None not in t.players: raise ValueError('Table unavailable')
                    if number>=8:
                        if t.players[0] is not None: raise ValueError('Table unavailable')
                        t.players=[key,'bot']
                    else: t.players[t.players.index(None)]=key
                    t.bump()
                    if all(t.players): t.start(self.die)
                player=t.players.index(key); self.seen[key]=now
                if op!=STATE:
                    if revision!=t.revision: raise ValueError('Stale revision')
                    if op==REMATCH:
                        if t.phase!=WON: raise ValueError('Rematch unavailable')
                        t.ready|=1<<player
                        if number>=8: t.ready|=2
                        t.bump()
                        if t.ready==3: t.start(self.die)
                    elif op in (ACCEPT,DROP):
                        if t.phase!=DOUBLE or player==t.turn: raise ValueError('No double offered')
                        if op==DROP: t.win(t.turn,1)
                        else: t.cube*=2; t.owner=player; t.phase=ROLL; t.bump()
                    else:
                        if player!=t.turn: raise ValueError('Opponent turn')
                        if op==THROW:
                            if t.phase!=ROLL: raise ValueError('Already rolled')
                            t.roll(self.die(),self.die()); t.phase=MOVE; t.bump()
                        elif op==TURN:
                            if t.phase!=MOVE: raise ValueError('No roll')
                            t.play_turn([tuple(args[i:i+3]) for i in range(0,count*3,3)])
                        elif op==OFFER:
                            if t.phase!=ROLL or t.cube>=64 or t.owner not in (2,player): raise ValueError('Cannot double')
                            t.phase=DOUBLE; t.bump()
                if number>=8: t.bot(self.die)
                data=t.snapshot(player)
        except ValueError: status=1
        frames=[bytes([VERSION,seq,seat,status])+struct.pack('<HH',0,len(data))+data]
        if key in self.clients or len(self.clients)<128: self.clients[key]=(now,bytes(request),frames)
        return frames
