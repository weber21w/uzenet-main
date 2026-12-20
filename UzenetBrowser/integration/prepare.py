#!/usr/bin/env python3
"""Stage shared browser-service changes without editing the parent repo."""
import difflib
import hashlib
import importlib.util
import json
from pathlib import Path
HERE=Path(__file__).resolve().parent
REPO=HERE.parent.parent
PATHS=("uzenet-room/uzenet-room-server.h","uzenet-room/uzenet-room-server.c",
       "uzenet-identity/uzenet-permissions.h","uzenet-identity/uzenet-identity-server.c",
       "uzenet-api/account_store.py","uzenet-site/admin/admin.js","uzenet-site/account.js")

def once(text,before,after):
    if text.count(before)!=1:raise ValueError(f"expected one source anchor: {before!r}")
    return text.replace(before,after,1)

def transform(path,text):
    if path==PATHS[0]:
        return once(text,"#define TUNNEL_UNFS                    10\n",
                    "#define TUNNEL_UNFS                    10\n#define TUNNEL_WEB_BROWSER             11\n#define ROOM_WEB_BROWSER_MAX_PAYLOAD   80u\n")
    if path==PATHS[1]:
        text=once(text,"\t\tcase TUNNEL_UNOS: return UZ_PERM_SSH_USE;\n",
                  "\t\tcase TUNNEL_UNOS: return UZ_PERM_SSH_USE;\n\t\tcase TUNNEL_WEB_BROWSER: return UZ_PERM_BROWSER_USE;\n")
        text=once(text,"\tif(len > ROOM_MAX_FRAME_PAYLOAD){\n",
                  "\t/* Browser output is private and bounded by the AVR reply buffer. */\n"
                  "\tif(tunnel_id == TUNNEL_WEB_BROWSER &&\n"
                  "\t   (uid == ROOM_SVC_UID_BROADCAST || uid == 0xffff ||\n"
                  "\t    len > ROOM_WEB_BROWSER_MAX_PAYLOAD)) return;\n\n"
                  "\tif(len > ROOM_MAX_FRAME_PAYLOAD){\n")
        text=once(text,"\t\t\tif(tunnel_id == TUNNEL_UNOS && !(c->ident.permissions & UZ_PERM_SSH_USE)) continue;\n",
                  "\t\t\tif(tunnel_id == TUNNEL_UNOS && !(c->ident.permissions & UZ_PERM_SSH_USE)) continue;\n"
                  "\t\t\tif(tunnel_id == TUNNEL_WEB_BROWSER &&\n"
                  "\t\t\t   (c->ident.permissions & (UZ_PERM_ROOM_USE | UZ_PERM_BROWSER_USE)) !=\n"
                  "\t\t\t   (UZ_PERM_ROOM_USE | UZ_PERM_BROWSER_USE)) continue;\n")
        text=once(text,"\t\t\tuint32_t required_permission = tunnel_permission_bit(tid);\n",
                  "\t\t\tuint32_t required_permission = tunnel_permission_bit(tid);\n"
                  "\t\t\tint authorized = required_permission &&\n"
                  "\t\t\t    (c->ident.permissions & required_permission) &&\n"
                  "\t\t\t    (tid != TUNNEL_WEB_BROWSER ||\n"
                  "\t\t\t     ((c->ident.permissions & UZ_PERM_ROOM_USE) &&\n"
                  "\t\t\t      len <= ROOM_WEB_BROWSER_MAX_PAYLOAD));\n")
        text=once(text,'ua_event("room.tunnel_request","operation",audit_op,!!(c->ident.permissions & required_permission));',
                  'ua_event("room.tunnel_request","operation",audit_op,authorized);')
        text=once(text,"\t\t\tif(required_permission &&\n\t\t\t   (c->ident.permissions & required_permission)){\n","\t\t\tif(authorized){\n")
        text=once(text,"\tc->tcp_gameplay = (mode & PROBE_MODE_TCP_GAMEPLAY) ? 1 : 0;\n",
                  '\t/* Browser identifies the cartridge without entering game admission. */\n\tconst int web_browser = !memcmp(rom8, "UZWEB001", 8);\n'
                  "\tc->tcp_gameplay = !web_browser && (mode & PROBE_MODE_TCP_GAMEPLAY) ? 1 : 0;\n")
        return once(text,"\trsvp_pick_for_probe(uid, rom8, mode, client_index, &rsvp_id, token);\n",
                    "\tif(!web_browser)\n\t\trsvp_pick_for_probe(uid, rom8, mode, client_index, &rsvp_id, token);\n")
    if path==PATHS[2]:
        text=once(text,"#define UZ_PERM_LICHESS_USE        UINT32_C(0x00001000)\n",
                  "#define UZ_PERM_LICHESS_USE        UINT32_C(0x00001000)\n#define UZ_PERM_BROWSER_USE        UINT32_C(0x00008000)\n")
        return once(text,"\tUZ_PERM_LICHESS_USE | UZ_PERM_DEVELOPER_UPLOAD | UZ_PERM_ADMIN_ACCESS)",
                    "\tUZ_PERM_LICHESS_USE | UZ_PERM_BROWSER_USE | \\\n\tUZ_PERM_DEVELOPER_UPLOAD | UZ_PERM_ADMIN_ACCESS)")
    if path==PATHS[3]:
        return once(text,'\tif(!strcmp(name, "lichess.use")) return UZ_PERM_LICHESS_USE;\n',
                    '\tif(!strcmp(name, "lichess.use")) return UZ_PERM_LICHESS_USE;\n\tif(!strcmp(name, "browser.use")) return UZ_PERM_BROWSER_USE;\n')
    if path==PATHS[4]:
        text=once(text,'    "ssh.use",\n','    "ssh.use",\n    "browser.use",\n')
        specification=importlib.util.spec_from_file_location(
            "browser_permission_defaults",HERE.parent/"permissions"/"prepare.py")
        policy=importlib.util.module_from_spec(specification)
        specification.loader.exec_module(policy)
        return policy.transform(text)
    if path in PATHS[5:]:
        return once(text,'"ssh.use":"SSH",','"ssh.use":"SSH",\n'+('\t' if '/admin/' in path else '\t\t')+'"browser.use":"Web browser",')
    raise ValueError(path)

def already_applied():
    manifest=HERE/"manifest.json"
    if not manifest.exists():return False
    entries=json.loads(manifest.read_text())["files"]
    if {item["path"] for item in entries}!=set(PATHS) or len(entries)!=len(PATHS):
        raise ValueError("Unexpected existing shared integration file list")
    states=[]
    for item in entries:
        source=(REPO/item["path"]).read_bytes()
        staged=(HERE/"staged"/item["path"]).read_bytes()
        if hashlib.sha256(staged).hexdigest()!=item["after_sha256"]:
            raise ValueError("Staged file differs from reviewed manifest: "+item["path"])
        digest=hashlib.sha256(source).hexdigest()
        if digest==item["after_sha256"]:states.append("after")
        elif digest==item["before_sha256"]:states.append("before")
        else:raise ValueError("Shared source conflicts with reviewed manifest: "+item["path"])
    if len(set(states))!=1:raise ValueError("Mixed original/applied shared source state; no staged files were written")
    return states[0]=="after"

def main():
    if already_applied():
        print("Shared integration already applied; staged files and manifest unchanged")
        return
    entries=[];patch=[]
    for relative in PATHS:
        raw=(REPO/relative).read_bytes();text=raw.decode().replace("\r\n","\n")
        changed=transform(relative,text);crlf=b"\r\n" in raw
        after=changed.replace("\n","\r\n").encode() if crlf else changed.encode()
        target=HERE/"staged"/relative;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(after)
        entries.append(dict(path=relative,before_sha256=hashlib.sha256(raw).hexdigest(),after_sha256=hashlib.sha256(after).hexdigest(),line_endings="CRLF" if crlf else "LF"))
        patch.extend(difflib.unified_diff(text.splitlines(keepends=True),changed.splitlines(keepends=True),fromfile="a/"+relative,tofile="b/"+relative))
    (HERE/"browser-service.patch").write_text("".join(patch))
    (HERE/"manifest.json").write_text(json.dumps(dict(tunnel=11,permission="browser.use",permission_bit="0x00008000",files=entries),indent=2)+"\n")
    print(f"Prepared {len(entries)} files under {HERE/'staged'}; parent repo unchanged")

if __name__=="__main__":main()
