#!/usr/bin/env python3
"""Apply narrow signup-agreement changes to reviewed source, preserving other work."""
from pathlib import Path
import argparse
import hashlib
import html
import importlib.util
import json

ROOT=Path(__file__).resolve().parent

def replace(text,old,new):
    if text.count(old)!=1:raise ValueError('Expected one signup source anchor: '+old[:100])
    return text.replace(old,new,1)

def transform(name,text):
    if name=='api/app.py':
        text=replace(text,'from signup_email import SignupEmail\n','from signup_email import SignupEmail\nimport signup_terms\n')
        text=replace(text,'            if path == "/api/config" and method == "GET":',
                     '            if path == "/api/service-agreement" and method == "GET":\n                return self._json(start_response, 200, signup_terms.public_agreement())\n\n            if path == "/api/config" and method == "GET":')
        anchor='            if path == "/api/register" and method == "POST":'
        pos=text.index(anchor);before=text[:pos]
        boundary='            if path == "/api/recover-account"'
        text_part,after=text[pos:].split(boundary,1)
        text_part=replace(text_part,'                data = self._read_json(environ)\n',
                          '                data = self._read_json(environ)\n                signup_terms.require_acceptance(data.get("terms_accepted"), data.get("terms_version"))\n')
        text_part=replace(text_part,'                    email_token=str(data.get("email_token", "")) if self.signup_email.required else None,',
                          '                    email_token=str(data.get("email_token", "")) if self.signup_email.required else None,\n                    terms_accepted=data["terms_accepted"], terms_version=data["terms_version"],')
        return before+text_part+boundary+after
    if name=='api/account_store.py':
        text=replace(text,'            db.execute("BEGIN IMMEDIATE")\n            audit_columns',
                     '            db.execute("BEGIN IMMEDIATE")\n            from signup_terms import initialize as initialize_agreements\n            initialize_agreements(db)\n            audit_columns')
        text=replace(text,'        *, email_token: str | None = None,\n    ) -> tuple[int, str]:',
                     '        *, email_token: str | None = None,\n        terms_accepted: bool = False, terms_version: str | None = None,\n        terms_source: str = "website",\n    ) -> tuple[int, str]:\n        if terms_version is not None or terms_accepted:\n            from signup_terms import require_acceptance\n            require_acceptance(terms_accepted, terms_version)')
        text=replace(text,'            self._audit(db, "account.registered", user_id, remote_ip)',
                     '            if terms_version is not None:\n                from signup_terms import record as record_agreement\n                record_agreement(db, user_id, terms_version, now, remote_ip, terms_source)\n            self._audit(db, "account.registered", user_id, remote_ip)')
        return text
    if name=='site/register.html':
        text=replace(text,'\t\t\t<form id="emailForm"',
                     '\t\t\t<section aria-labelledby="agreementHeading">\n\t\t\t\t<h2 id="agreementHeading">Service agreement and activity logging</h2>\n\t\t\t\t<div id="agreementText"><p>Loading the current service agreement…</p></div>\n\t\t\t\t<p class="small"><a class="textLink" id="agreementLink" href="/service-agreement.html" target="_blank" rel="noopener">Read the agreement on its own page</a></p>\n\t\t\t</section>\n\t\t\t<form id="emailForm"')
        text=replace(text,'\t\t\t\t<button class="btn primary full" id="registerButton"',
                     '\t\t\t\t<label class="presenceCheckbox"><input id="acceptTerms" type="checkbox" required /> I have read and agree to the service agreement and activity logging notice above.</label>\n\t\t\t\t<button class="btn primary full" id="registerButton"')
        return replace(text,'/register.js?v=20261021-untool','/register.js?v=20261214-agreement-v1')
    if name=='site/register.js':
        text=replace(text,'let turnstileToken = "";','let turnstileToken = "";\nlet agreementVersion = "";')
        text=replace(text,'\t\tconst config = await response.json();',
                     '\t\tconst config = await response.json();\n\t\tconst agreementResponse = await fetch("/api/service-agreement", {credentials:"include", cache:"no-store"});\n\t\tconst agreement = await agreementResponse.json();\n\t\tif(!agreementResponse.ok || !agreement.version || !Array.isArray(agreement.paragraphs) || !agreement.paragraphs.length) throw new Error("The service agreement could not be loaded. Reload before signing up.");\n\t\tagreementVersion = agreement.version;\n\t\tbyId("agreementText").replaceChildren(...agreement.paragraphs.map(text => { const p=document.createElement("p"); p.textContent=text; return p; }));\n\t\tbyId("agreementLink").href = agreement.url;')
        text=replace(text,'\tconst password = byId("password").value;',
                     '\tif(!agreementVersion || !byId("acceptTerms").checked){\n\t\tmessage("Read and agree to the service agreement and activity logging notice first.", "error");\n\t\treturn;\n\t}\n\tconst password = byId("password").value;')
        return replace(text,'\t\t\t\temail_token: emailToken,',
                       '\t\t\t\temail_token: emailToken,\n\t\t\t\tterms_accepted: byId("acceptTerms").checked,\n\t\t\t\tterms_version: agreementVersion,')
    raise ValueError(name)

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--baseline',type=Path,default=ROOT/'baseline');parser.add_argument('--output',type=Path,default=ROOT/'staged')
    args=parser.parse_args();manifest={}
    for name in ('api/app.py','api/account_store.py','site/register.html','site/register.js'):
        original=(args.baseline/name).read_bytes();text=original.decode().replace('\r\n','\n')
        new=transform(name,text);raw=new.replace('\n','\r\n').encode() if b'\r\n' in original else new.encode()
        path=args.output/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(raw)
        manifest[name]={'before':hashlib.sha256(original).hexdigest(),'after':hashlib.sha256(raw).hexdigest()}
    spec=importlib.util.spec_from_file_location('agreement',ROOT/'staged/api/signup_terms.py');policy=importlib.util.module_from_spec(spec);spec.loader.exec_module(policy)
    paragraphs='\n'.join('<p>'+html.escape(text)+'</p>' for text in policy.PARAGRAPHS)
    page=f'''<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>{html.escape(policy.TITLE)}</title><link rel="stylesheet" href="/app.css?v=20261020-accounts"></head><body><header class="topbar"><a class="wordmark" href="/">UzeNet</a><nav class="nav"><a href="/register.html">Create account</a><a href="/account.html">Account</a></nav></header><main class="narrow"><section class="card pageCard"><h1>{html.escape(policy.TITLE)}</h1><p class="small">Version {policy.VERSION}</p>{paragraphs}<p class="small">Agreement SHA-256: <code>{policy.DIGEST}</code></p></section></main></body></html>'''
    for name in ('site/service-agreement.html','site/service-agreement-'+policy.VERSION+'.html'):
        (args.output/name).write_text(page+'\n');manifest[name]={'before':None,'after':hashlib.sha256((page+'\n').encode()).hexdigest()}
    module=args.output/'api/signup_terms.py';manifest['api/signup_terms.py']={'before':None,'after':hashlib.sha256(module.read_bytes()).hexdigest()}
    (args.output/'manifest.json').write_text(json.dumps(dict(version=policy.VERSION,terms_sha256=policy.DIGEST,files=manifest),indent=2)+'\n')
    print('Prepared explicit agreement, API enforcement and acceptance records')

if __name__=='__main__':main()
