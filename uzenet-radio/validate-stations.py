#!/usr/bin/env python3
"""Probe curated UzeNet Radio endpoints and write an atomic health snapshot."""
from __future__ import annotations
import argparse, json, os, re, tempfile, time
from pathlib import Path
from urllib.request import Request, urlopen
from urllib.error import HTTPError, URLError

PLAYLIST_TYPES=("mpegurl","scpls","xspf","playlist")
URL_RE=re.compile(r"https?://[^\s<>'\"]+")

def parse_manifest(path: Path):
    for raw in path.read_text(encoding="utf-8").splitlines():
        line=raw.strip()
        if not line or line.startswith("#"): continue
        parts=[p.strip() for p in line.split("\t")]
        if len(parts)==4:
            _station_id,genre,name,spec=parts
        elif len(parts)==3:
            genre,name,spec=parts
        else:
            continue
        endpoints=[u.strip() for u in spec.split("|") if u.strip().startswith(("http://","https://"))]
        if name and endpoints: yield genre,name,endpoints

def first_playlist_url(data: bytes):
    text=data.decode("utf-8","replace")
    for line in text.splitlines():
        line=line.strip()
        if line.startswith(("http://","https://")): return line
    m=URL_RE.search(text)
    return m.group(0) if m else None

def probe(url: str, timeout: float, nested=True):
    started=time.monotonic()
    req=Request(url,headers={"User-Agent":"UzeNetRadioHealth/1.0","Icy-MetaData":"1","Range":"bytes=0-4095"})
    try:
        with urlopen(req,timeout=timeout) as r:
            data=r.read(4096)
            final=r.geturl()
            ctype=(r.headers.get("Content-Type") or "").lower()
            status=getattr(r,"status",200)
        if not data: raise ValueError("empty response")
        is_playlist=any(t in ctype for t in PLAYLIST_TYPES) or url.lower().split("?",1)[0].endswith((".m3u",".m3u8",".pls",".xspf"))
        nested_url=first_playlist_url(data) if is_playlist and nested else None
        nested_result=probe(nested_url,timeout,False) if nested_url and nested_url!=url else None
        ok=bool(nested_result["ok"] if nested_result else True)
        return {"ok":ok,"url":url,"final_url":final,"status":status,
                "content_type":ctype,"latency_ms":round((time.monotonic()-started)*1000),
                "resolved_url":nested_url,"resolved":nested_result}
    except (HTTPError,URLError,OSError,ValueError) as e:
        return {"ok":False,"url":url,"latency_ms":round((time.monotonic()-started)*1000),
                "error":str(e)[:200]}

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("--manifest",default="/etc/uzenet-radio/stations.tsv")
    ap.add_argument("--output",default="/var/lib/uzenet-radio/station-health.json")
    ap.add_argument("--timeout",type=float,default=6.0)
    ap.add_argument("--summary-output",default="",
                    help="compact TSV for the Radio daemon; defaults beside JSON output")
    ap.add_argument("--strict",action="store_true",help="exit nonzero when any station is unhealthy")
    args=ap.parse_args()
    manifest=Path(args.manifest); output=Path(args.output)
    report={"generated_unix":int(time.time()),"manifest":str(manifest),"stations":[]}
    failures=0
    for genre,name,endpoints in parse_manifest(manifest):
        checks=[probe(url,args.timeout) for url in endpoints]
        healthy=next((i for i,c in enumerate(checks) if c["ok"]),None)
        if healthy is None: failures+=1
        report["stations"].append({"genre":genre,"name":name,"healthy":healthy is not None,
                                   "preferred_endpoint":healthy,"endpoints":checks})
    output.parent.mkdir(parents=True,exist_ok=True)
    fd,tmp=tempfile.mkstemp(prefix=output.name+".",dir=output.parent)
    try:
        with os.fdopen(fd,"w",encoding="utf-8") as f:
            json.dump(report,f,indent=2,sort_keys=True); f.write("\n"); f.flush(); os.fsync(f.fileno())
        os.replace(tmp,output)
    finally:
        if os.path.exists(tmp): os.unlink(tmp)

    summary = Path(args.summary_output) if args.summary_output else output.with_suffix(".tsv")
    summary.parent.mkdir(parents=True,exist_ok=True)
    fd,tmp=tempfile.mkstemp(prefix=summary.name+".",dir=summary.parent)
    try:
        with os.fdopen(fd,"w",encoding="utf-8") as f:
            f.write(f"# generated_unix={report['generated_unix']}\n")
            f.write("# healthy\tpreferred_endpoint\tendpoint_count\tlatency_ms\tcodec\tname\n")
            for station in report["stations"]:
                preferred=station["preferred_endpoint"]
                check=station["endpoints"][preferred] if preferred is not None else None
                deepest=check
                while deepest and deepest.get("resolved"):
                    deepest=deepest["resolved"]
                ctype=(deepest or check or {}).get("content_type","")
                codec=""
                if "mpeg" in ctype and "mpegurl" not in ctype: codec="MP3"
                elif "aac" in ctype: codec="AAC"
                elif "ogg" in ctype: codec="OGG"
                elif "flac" in ctype: codec="FLAC"
                elif "mpegurl" in ctype or "apple" in ctype: codec="HLS"
                latency=(check or {}).get("latency_ms",0)
                safe_name=station["name"].replace("\t"," ").replace("\r"," ").replace("\n"," ")
                f.write(f"{1 if station['healthy'] else 0}\t")
                f.write(f"{preferred if preferred is not None else 255}\t")
                f.write(f"{len(station['endpoints'])}\t{latency}\t{codec}\t{safe_name}\n")
            f.flush(); os.fsync(f.fileno())
        os.replace(tmp,summary)
    finally:
        if os.path.exists(tmp): os.unlink(tmp)
    print(f"checked {len(report['stations'])} stations; {failures} unhealthy")
    return 1 if args.strict and failures else 0
if __name__=="__main__": raise SystemExit(main())
