#!/usr/bin/env python3
"""Original END serialization and WIN category/occupation rules; no timing fit."""
import argparse,csv,gzip,hashlib,json,random,zipfile
from analyze_reference_tas import variables
from applesoft_float import encode
from build_raft_resume_vectors import tables
from score_rules_oracle import ROOT,score_rules,enter_line,line_address

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--cases',type=int,default=1024);args=ap.parse_args();folder=ROOT/'tests/build/tas-replay/score85';m=json.loads((folder/'replay_manifest.json').read_text());assert not m['core_modified']and m['score_trace']
 for n in ('snapshots.zip','score.tsv'):assert hashlib.sha256((folder/n).read_bytes()).hexdigest()==m['capture_files'][n]
 rows={r['tag']:r for r in csv.DictReader((folder/'score.tsv').open(),delimiter='\t')};proof=[];cases=[];gen=random.Random(0x8513025)
 with zipfile.ZipFile(folder/'snapshots.zip')as z,score_rules()as run:
  for start,end in (('END_0001_50050','END_0001_50060'),('WIN_0130','WIN_0199'),('WIN_0305','WIN_0310'),('WIN_0625','WIN_0630')):
   raw=z.read('score/'+start+'.bin');out=run(raw,z.read('score/'+start+'_lc.bin'),int(rows[end]['line']),row=rows[start]);expected=z.read('score/'+end+'.bin');assert variables(out)==variables(expected),(start,'original semantic state');proof.append(dict(entry=start,exit=end,state_matches=True))
  end_raw=z.read('score/END_0001_50050.bin');end_card=z.read('score/END_0001_50050_lc.bin');win_raw=z.read('score/WIN_0625.bin');win_card=z.read('score/WIN_0625_lc.bin');sc,ar,_=tables(end_raw);win_sc,_,_=tables(win_raw);initial=variables(end_raw);s=initial['scalars'];old=initial['arrays']['I']['values'][2:9]
  def execute(inp,original=False):
   b=bytearray(end_raw)
   for n,v in (('NP',inp['population']),('H',inp['health']+inp['health_frac']/256),('MY',inp['money']/20)):b[sc[n]:sc[n]+5]=encode(v)
   for i,v in enumerate(inp['items']):b[ar['I']+(i+2)*5:ar['I']+(i+3)*5]=encode(v+(0.5 if i==0 and inp['half_ox'] else 0))
   b[915]=inp['occupation']
   if original:b=bytearray(end_raw)
   packet=run(b,end_card,50080,row=rows['END_0001_50050']);assert variables(packet)['random_state']==initial['random_state']
   w=bytearray(win_raw);w[900:918]=packet[900:918];w[win_sc['F']:win_sc['F']+5]=encode(0);w=run(enter_line(w,130),win_card,199);base=variables(w)['arrays']['PT']['values'][8:16];w=run(enter_line(w,305),win_card,310);base_total=variables(w)['scalars']['SC'];w=run(enter_line(w,625),win_card,610,630);a=variables(w)
   assert a['random_state']==variables(win_raw)['random_state'];points=a['arrays']['PT']['values'][8:16];total=a['scalars']['SC'];assert sum(points)==total
   r=enter_line(w,630);colon=r.index(58,line_address(r,630)+4);rating_state=variables(run(r,win_card,65535,stop_ptr=colon));rating=int(rating_state['scalars']['R'])
   cases.append(dict(original=original,input=inp,packet=list(packet[900:918]),base_points=list(map(int,base)),base_total=int(base_total),final_points=list(map(int,points)),score=int(total),rating=rating,no_rng_consumption=True))
  inp=dict(population=int(s['NP']),health=int(s['H']),health_frac=0,money=round(s['MY']*20),items=list(map(int,old)),half_ox=False,occupation=end_raw[915]);execute(inp,True);assert cases[-1]['score']==1798 and cases[-1]['final_points']==list(map(int,variables(z.read('score/WIN_0630.bin'))['arrays']['PT']['values'][8:16]));assert cases[-1]['packet']==list(z.read('score/WIN_0130.bin')[900:918])
  for health in (0,34,35,69,70,104,105,139):
   for occupation in (1,2,3):
    for half in (False,True):
     for money in (99,100,101):
      for population in (1,5):execute(dict(population=population,health=health,health_frac=255 if health<139 else 0,money=money,items=[8,12,49,2,1,3,24],half_ox=half,occupation=occupation))
  for i in range(args.cases):
   items=[gen.randrange(0,21),gen.randrange(0,256),gen.choice((0,1,49,50,51,99,100,65535,gen.randrange(65536))),*[gen.randrange(0,256)for _ in range(3)],gen.choice((0,1,24,25,26,49,50,65535,gen.randrange(65536)))]
   execute(dict(population=gen.randrange(1,6),health=gen.randrange(140),health_frac=gen.randrange(256),money=gen.choice((0,1,19,20,99,100,101,65535,gen.randrange(65536))),items=items,half_ox=bool(gen.randrange(2)),occupation=gen.randrange(1,4)))
   if (i+1)%256==0:print('Original scoring boundaries',i+1,flush=True)
 data=dict(cases=cases,original_proof=proof,provenance=m,oracle=run.provenance,scope='Unmodified END50050..50070 and WIN130/140/305/625 numeric rules. One real TAS result plus labeled population/health/half-ox/inventory/cash/occupation boundaries; source-byte-representable numeric inputs are not all reachable complete games. Layout and timing excluded.')
 path=ROOT/'tests/fixtures/score_rules_original.json.gz';path.write_bytes(gzip.compress(json.dumps(data,separators=(',',':')).encode(),mtime=0));print('Source scores',len(cases),'fixture bytes',path.stat().st_size)
if __name__=='__main__':main()
