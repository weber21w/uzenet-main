from pathlib import Path
r=Path('/mnt/c/uzenet-master/client-programs/ColumnsUzenet')
p=r/'tests/test_netplay.c';s=p.read_text().replace('for(unsigned i=0;i<CN_BATCH;i++) CN_Capture(a,0);CN_Flush(a);','for(unsigned i=0;i<CN_BATCH;i++) CN_Capture(a,0);\n        CN_Flush(a);');p.write_text(s)
p=r/'tools/check_network_avr.py';s=p.read_text();s=s.replace('seen=[{},{}];compared=set()', 'seen=[[{},{}],[{},{}]];compared=set();initialized=[False,False];max_ahead=0;curse_seen=False;garbage_seen=False;final_seen=False')
s=s.replace("'cursorpos':1,'padstate':4,'oldpadstate':4}","'cursorpos':1,'padstate':4,'oldpadstate':4}\nfor name in ('magicjewelsonscreen','game_state','level','winner','cursorpos'): del sizes[name]\nsizes['lfsr']=4")
s=s.replace("if(uo_next(client+i,now,packet,dst))", "if(uo_next(client+i,now,packet,dst))") # append controlled radio stalls into fixture source
s=s.replace("(D/'peer.c').write_text(fixture)","fixture=fixture.replace('if(uo_next(client+i,now,packet,dst)){', 'if((now%300u)<(i?220u:180u) && uo_next(client+i,now,packet,dst)){')\n(D/'peer.c').write_text(fixture)")
start=s.index("                tick=value(i,'play.tick')");end=s.index("                a.command('BREAK CLEAR ALL')",start)
s=s[:start]+'''                if not initialized[i]:
                    # Same authored starting board on both replicas: scoring
                    # creates real curse attacks, and score funds garbage.
                    for p in range(2):
                        for name,data in [('state',[32]),('score',[30]),('flashingjeweltimer',[1])]:
                            a.command(f'WRITE_MEM SRAM {symbols[name]+p} '+' '.join(map(str,data)))
                        a.command(f'WRITE_MEM SRAM {symbols["well"]+96*p+90} 1 1 1')
                    initialized[i]=True
                for owner in range(2):
                    tick=value(i,'play.captured' if owner==i else 'play.tick')
                    if tick and tick not in seen[i][owner]:
                        snap={name:a.memory('SRAM',symbols[name]+size//2*owner,size//2).hex() for name,size in sizes.items()}
                        # Result presentation is shared after both final records;
                        # it is not part of either well's simulation timeline.
                        snap.pop('state')
                        seen[i][owner][tick]=snap
                        if tick in seen[i^1][owner]:
                            for name in snap:assert snap[name]==seen[i^1][owner][tick][name],(field,owner,tick,name,snap[name],seen[i^1][owner][tick][name])
                            compared.add((owner,tick))
                    curse_seen |= bool(a.memory('SRAM',symbols['cursetype']+owner,1)[0]&63)
                    garbage_seen |= bool(a.memory('SRAM',symbols['crashheight']+owner,1)[0])
                max_ahead=max(max_ahead,(value(i,'play.captured')-value(i,'play.tick'))&65535 if value(i,'play.captured')>=value(i,'play.tick') else 0)
                final_seen |= a.memory('SRAM',symbols['network_done'],1)[0]==3
'''+s[end:]
s=s.replace('if len(compared)>=500:break','if len(compared)>=800 and final_seen:break').replace('assert dropped and len(compared)>=500','assert dropped and len(compared)>=800 and max_ahead>=4 and curse_seen and garbage_seen and final_seen,(len(compared),max_ahead,curse_seen,garbage_seen,final_seen)')
s=s.replace('hardware_tested=False)', 'hardware_tested=False,local_moveahead_ticks=max_ahead,curse_applied=curse_seen,garbage_applied=garbage_seen,final_handshake=final_seen)')
p.write_text(s)
