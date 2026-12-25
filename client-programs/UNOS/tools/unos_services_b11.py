#!/usr/bin/env python3
"""UNOS Build 11 Server Services: Autonomous In-UNOS AI Builder Agent ('tui:agent').

Runs a sandboxed multi-step tool-calling AI agent inside UNOS 80x23 TUI supporting:
  - Gemini (Google AI), OpenAI, Anthropic, and Custom/Ollama OpenAI-compatible endpoints
  - Encrypted BYO user API keys stored in H:/.unos_agent.json (HMAC-SHA256 CTR)
  - Optional admin-hosted server key gated by 'unos.agent' permission in accounts.db
  - Real sandboxed UNOS tools: H:/ file R/W, real avr-gcc Mode 1/3 .UZE builds,
    real vmcc .UAP app builds, sandboxed Python 3 execution, and UzeMail notifications.
"""
from __future__ import annotations

import collections
import hashlib
import hmac
import json
import os
import pathlib
import re
import secrets
import sqlite3
import subprocess
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.request

import unos_services_extra as _usvc2
import unos_services_b9 as _usvc9
import unos_services_b10 as _usvc10


_AGENT_PROVIDERS = [
    ("gemini",    "Gemini",    "gemini-2.5-flash",          "https://generativelanguage.googleapis.com"),
    ("openai",    "OpenAI",    "gpt-4o-mini",               "https://api.openai.com"),
    ("anthropic", "Anthropic", "claude-sonnet-4-20250514",  "https://api.anthropic.com"),
    ("custom",    "Ollama/OAI","llama3.1",                  "http://127.0.0.1:11434"),
]

_QUICK_PROMPTS = [
    "Build a playable Mode 1 Uzebox Pong game in H:/UZEBOX/PONG.C and compile it to .UZE",
    "Build a Mode 1 Uzebox falling-blocks arcade game in H:/UZEBOX/BLOCKS.C and compile it",
    "Write a Python script in H:/PY/ART.PY that prints an ASCII spaceship and run it",
    "Create a UNOS desktop counter app in H:/COUNTER.C and compile it to COUNTER.UAP",
]

_SYSTEM_PROMPT = """You are the UNOS Autonomous Builder Agent running inside UzenetOS (UNOS) on an Uzebox (ATmega644 + ESP8266 Coprocessor).
You can build REAL ATmega644 Uzebox .UZE games (Mode 1 or Mode 3), UNOS .UAP desktop VM apps, and Python scripts inside the user's H:/ drive!

ALWAYS respond with a SINGLE valid JSON object (no markdown fences, no extra prose outside JSON):
Either call ONE tool:
  {"tool": "<name>", "args": {...}, "thought": "<short 1-line status>"}
Or finish and report to the user:
  {"done": "<concise final summary including saved file paths and web URLs>"}

Available tools:
1. list_files: {"subdir": ""} -> lists files in H:/<subdir>
2. read_file:  {"path": "UZEBOX/HELLO.C"} -> reads a file from H:/
3. write_file: {"path": "UZEBOX/PONG.C", "content": "..."} -> writes text file to H:/
4. build_uze:  {"path": "UZEBOX/PONG.C", "mode": 1} -> compiles real ATmega644 .UZE via avr-gcc + packrom (mode 1 or 3). For Mode 1 include <avr/pgmspace.h>, <uzebox.h>, "sdk_font6x8.inc" (uses SetFontTable(font), ClearVram(), Print(x,y,PSTR("...")), PrintChar(x,y,c), PrintInt(x,y,v,0), ReadJoypad(0), WaitVsync(1)). If compilation fails, fix the errors and re-run build_uze!
5. build_uapp: {"path": "COUNTER.C", "kind": 5} -> compiles UNOS VM GUI app (.UAP) via vmcc + pack_uapp.py (include "unos_app.h").
6. run_python: {"code": "print(2+2)"} -> runs sandboxed Python 3 (math, random, json, etc.).
7. send_mail:  {"subject": "Build Ready", "body": "..."} -> sends UzeMail to the user.

Keep responses compact and always verify builds compile cleanly before returning {"done": ...}!
"""


def _read_agent_env() -> dict[str, str]:
    out = {
        "secret": os.environ.get("UZENET_SESSION_SECRET", "").strip(),
        "key": os.environ.get("UNOS_AGENT_API_KEY", "").strip(),
        "provider": os.environ.get("UNOS_AGENT_PROVIDER", "gemini").strip().lower(),
        "model": os.environ.get("UNOS_AGENT_MODEL", "").strip(),
        "base_url": os.environ.get("UNOS_AGENT_BASE_URL", "").strip(),
    }
    if os.path.isfile("/etc/uzenet/api.env"):
        try:
            for ln in open("/etc/uzenet/api.env", encoding="utf-8", errors="ignore"):
                ln = ln.strip()
                if "=" not in ln or ln.startswith("#"):
                    continue
                k, v = ln.split("=", 1)
                v = v.strip().strip("'\"")
                if k == "UZENET_SESSION_SECRET" and not out["secret"]:
                    out["secret"] = v
                elif k == "UNOS_AGENT_API_KEY" and not out["key"]:
                    out["key"] = v
                elif k == "UNOS_AGENT_PROVIDER" and v:
                    out["provider"] = v.lower()
                elif k == "UNOS_AGENT_MODEL" and not out["model"]:
                    out["model"] = v
                elif k == "UNOS_AGENT_BASE_URL" and not out["base_url"]:
                    out["base_url"] = v
        except Exception:
            pass
    return out


def _enc_key_secret(plaintext: str, secret: str) -> str:
    if not plaintext:
        return ""
    nonce = secrets.token_bytes(16)
    root = (secret or "unos-local-fallback").encode("utf-8")
    ek = hmac.new(root, b"unos-agent-enc-v1", hashlib.sha256).digest()
    mk = hmac.new(root, b"unos-agent-mac-v1", hashlib.sha256).digest()
    raw = plaintext.encode("utf-8")
    stream = bytearray()
    ctr = 0
    while len(stream) < len(raw):
        stream.extend(hmac.new(ek, nonce + ctr.to_bytes(4, "big"), hashlib.sha256).digest())
        ctr += 1
    ct = bytes(a ^ b for a, b in zip(raw, stream))
    tag = hmac.new(mk, b"tag" + nonce + ct, hashlib.sha256).digest()
    return f"v1:{nonce.hex()}:{ct.hex()}:{tag.hex()}"


def _dec_key_secret(value: str, secret: str) -> str:
    if not value or not value.startswith("v1:"):
        return ""
    try:
        _, nh, ch, th = value.split(":", 3)
        nonce, ct, tag = bytes.fromhex(nh), bytes.fromhex(ch), bytes.fromhex(th)
        root = (secret or "unos-local-fallback").encode("utf-8")
        ek = hmac.new(root, b"unos-agent-enc-v1", hashlib.sha256).digest()
        mk = hmac.new(root, b"unos-agent-mac-v1", hashlib.sha256).digest()
        exp = hmac.new(mk, b"tag" + nonce + ct, hashlib.sha256).digest()
        if not hmac.compare_digest(tag, exp):
            return ""
        stream = bytearray()
        ctr = 0
        while len(stream) < len(ct):
            stream.extend(hmac.new(ek, nonce + ctr.to_bytes(4, "big"), hashlib.sha256).digest())
            ctr += 1
        return bytes(a ^ b for a, b in zip(ct, stream)).decode("utf-8", "ignore")
    except Exception:
        return ""


def _user_has_hosted_agent_perm(user: str | None) -> bool:
    if not user:
        return False
    dbp = os.environ.get("UZENET_ACCOUNTS_DB") or "/var/lib/uzenet/accounts.db"
    if not os.path.isfile(dbp):
        return False
    try:
        con = sqlite3.connect(dbp, timeout=2.0)
        try:
            row = con.execute("SELECT id FROM users WHERE lower(display_name)=lower(?) AND status='active'", (user,)).fetchone()
            if not row:
                return False
            uid = int(row[0])
            if con.execute("SELECT 1 FROM browser_guests WHERE user_id=?", (uid,)).fetchone():
                return False
            if con.execute("SELECT 1 FROM account_founders WHERE user_id=?", (uid,)).fetchone():
                return True
            return bool(con.execute("SELECT 1 FROM user_permissions WHERE user_id=? AND permission='unos.agent'", (uid,)).fetchone())
        finally:
            con.close()
    except Exception:
        return False


def call_llm_chat(provider: str, model: str, api_key: str, base_url: str, messages: list[dict]) -> str:
    """Zero-dependency stdlib LLM client supporting Gemini, OpenAI, Anthropic & Ollama."""
    prov = provider.lower()
    if prov == "gemini":
        mdl = model or "gemini-2.5-flash"
        base = (base_url or "https://generativelanguage.googleapis.com").rstrip("/")
        url = f"{base}/v1beta/models/{mdl}:generateContent?key={api_key}"
        sys_txt = ""
        contents = []
        for m in messages:
            if m["role"] == "system":
                sys_txt += m["content"] + "\n"
            else:
                role = "model" if m["role"] == "assistant" else "user"
                contents.append({"role": role, "parts": [{"text": m["content"]}]})
        body = {
            "contents": contents,
            "generationConfig": {"temperature": 0.2, "responseMimeType": "application/json"},
        }
        if sys_txt:
            body["systemInstruction"] = {"parts": [{"text": sys_txt}]}
        req = urllib.request.Request(url, data=json.dumps(body).encode("utf-8"), headers={"Content-Type": "application/json"})
        with urllib.request.urlopen(req, timeout=35.0) as r:
            d = json.loads(r.read().decode("utf-8", "ignore"))
        cands = d.get("candidates") or []
        parts = (((cands[0].get("content") or {}).get("parts")) or []) if cands else []
        return "".join(str(p.get("text", "")) for p in parts)

    if prov == "anthropic":
        mdl = model or "claude-sonnet-4-20250514"
        base = (base_url or "https://api.anthropic.com").rstrip("/")
        url = f"{base}/v1/messages"
        sys_txt = "\n".join(m["content"] for m in messages if m["role"] == "system")
        msgs = [{"role": m["role"], "content": m["content"]} for m in messages if m["role"] != "system"]
        body = {"model": mdl, "max_tokens": 2048, "system": sys_txt, "messages": msgs}
        hdrs = {
            "Content-Type": "application/json",
            "x-api-key": api_key,
            "anthropic-version": "2023-06-01",
        }
        req = urllib.request.Request(url, data=json.dumps(body).encode("utf-8"), headers=hdrs)
        with urllib.request.urlopen(req, timeout=35.0) as r:
            d = json.loads(r.read().decode("utf-8", "ignore"))
        return "".join(str(b.get("text", "")) for b in (d.get("content") or []) if b.get("type") == "text")

    # OpenAI / Custom / Ollama OpenAI-compatible
    mdl = model or ("gpt-4o-mini" if prov == "openai" else "llama3.1")
    base = (base_url or ("https://api.openai.com" if prov == "openai" else "http://127.0.0.1:11434")).rstrip("/")
    url = base if base.endswith("/chat/completions") else f"{base}/v1/chat/completions"
    body = {"model": mdl, "messages": messages, "temperature": 0.2}
    hdrs = {"Content-Type": "application/json"}
    if api_key:
        hdrs["Authorization"] = f"Bearer {api_key}"
    req = urllib.request.Request(url, data=json.dumps(body).encode("utf-8"), headers=hdrs)
    with urllib.request.urlopen(req, timeout=40.0) as r:
        d = json.loads(r.read().decode("utf-8", "ignore"))
    ch = d.get("choices") or []
    return str(((ch[0].get("message") or {}).get("content")) or "") if ch else ""


def _extract_json_obj(text: str) -> dict | None:
    s = text.strip()
    if s.startswith("```"):
        s = re.sub(r"^```[a-zA-Z]*\n?", "", s)
        s = re.sub(r"\n?```$", "", s).strip()
    try:
        obj = json.loads(s)
        if isinstance(obj, dict):
            return obj
    except Exception:
        pass
    m = re.search(r"\{.*\}", s, re.S)
    if m:
        try:
            obj = json.loads(m.group(0))
            if isinstance(obj, dict):
                return obj
        except Exception:
            pass
    return None


class AgentToolBox:
    """Sandboxed UNOS tools scoped strictly to the user's H:/ drive and safe compilers."""

    def __init__(self, user: str | None, netfs, script_dir: pathlib.Path, mail_store=None):
        self.user = user
        self.netfs = netfs
        self.script_dir = script_dir
        self.mail_store = mail_store

    def _resolve_h(self, rel_path: str) -> pathlib.Path:
        if not self.user or self.netfs is None:
            raise PermissionError("Log in first to write files to H:/")
        clean = rel_path.replace("\\", "/").lstrip("/")
        if clean.upper().startswith("H:/"):
            clean = clean[3:]
        if ".." in pathlib.PurePosixPath(clean).parts:
            raise PermissionError("Path traversal blocked")
        root = self.netfs.user_root(self.user).resolve()
        tgt = (root / clean).resolve()
        if tgt != root and root not in tgt.parents:
            raise PermissionError("Escaped H:/ sandbox")
        return tgt

    def _find_sdk(self) -> pathlib.Path:
        for c in (self.script_dir / "uzebox-sdk", pathlib.Path("/opt/uzenet/unos-radio/uzebox-sdk")):
            if (c / "libuze_m1.a").is_file():
                return c
        return self.script_dir / "uzebox-sdk"

    def execute(self, tool: str, args: dict) -> str:
        try:
            if tool == "list_files":
                sub = str(args.get("subdir", ""))
                tgt = self._resolve_h(sub)
                if not tgt.exists():
                    return "(directory does not exist yet)"
                ents = sorted(p.name + ("/" if p.is_dir() else f" ({p.stat().st_size}B)") for p in tgt.iterdir())
                return "\n".join(ents[:40]) or "(empty)"

            if tool == "read_file":
                tgt = self._resolve_h(str(args.get("path", "")))
                if not tgt.is_file():
                    return "Error: file not found"
                return tgt.read_text(encoding="utf-8", errors="ignore")[:8000]

            if tool == "write_file":
                path = str(args.get("path", ""))
                content = str(args.get("content", ""))
                tgt = self._resolve_h(path)
                tgt.parent.mkdir(parents=True, exist_ok=True)
                raw = content.encode("utf-8")
                self.netfs.write_bytes(self.user, "H", tgt, raw, append=False)
                return f"Wrote H:/{path.lstrip('/')} ({len(raw)} bytes)"

            if tool == "build_uze":
                path = str(args.get("path", ""))
                mode = int(args.get("mode", 1))
                tgt = self._resolve_h(path)
                if not tgt.is_file():
                    return f"Error: source {path} not found"
                code = tgt.read_text(encoding="utf-8", errors="ignore")
                stem = tgt.stem.upper()[:8] or "AIGAME"
                ok, uze_bytes, info = _usvc9.compile_uzebox_c(
                    code, stem, self.user or "UNOS AI", self._find_sdk(),
                    extra_inc_dir=tgt.parent, mode=mode,
                )
                if not ok:
                    return "BUILD FAILED:\n" + "\n".join(info.get("errors", []))
                out_p = tgt.parent / f"{stem}.UZE"
                self.netfs.write_bytes(self.user, "H", out_p, uze_bytes, append=False)
                web_url = ""
                pub = pathlib.Path("/opt/uzenet/uzenet-site/downloads/unos-ide")
                try:
                    pub.mkdir(parents=True, exist_ok=True)
                    slug = re.sub(r"[^a-z0-9_\-]", "", f"{(self.user or 'ai').lower()}_{stem.lower()}")[:28] + ".uze"
                    (pub / slug).write_bytes(uze_bytes)
                    web_url = f" | Web: https://uzenet.us/downloads/unos-ide/{slug}"
                except Exception:
                    pass
                return f"BUILD OK! H:/UZEBOX/{stem}.UZE ({len(uze_bytes)}B, Flash={info['flash']}B/61440B, RAM={info['ram']}B){web_url}"

            if tool == "build_uapp":
                path = str(args.get("path", ""))
                kind = int(args.get("kind", 5))
                tgt = self._resolve_h(path)
                if not tgt.is_file():
                    return f"Error: source {path} not found"
                pack_py = self.script_dir / "pack_uapp.py"
                apps_dir = self.script_dir.parent / "apps"
                if not apps_dir.is_dir():
                    apps_dir = self.script_dir / "apps"
                stem = tgt.stem.upper()[:8] or "AIAPP"
                with tempfile.TemporaryDirectory(prefix="unos_ai_uap_") as td:
                    out_uap = pathlib.Path(td) / f"{stem}.UAP"
                    r = subprocess.run(
                        [sys.executable, str(pack_py), str(tgt), "-o", str(out_uap), "--kind", str(kind), "--title", stem],
                        capture_output=True, text=True, timeout=10,
                        cwd=str(apps_dir) if apps_dir.is_dir() else str(self.script_dir),
                    )
                    if r.returncode != 0 or not out_uap.is_file():
                        return "UAP BUILD FAILED: " + (r.stderr or r.stdout)[:300]
                    raw = out_uap.read_bytes()
                dst = self._resolve_h(f"{stem}.UAP")
                self.netfs.write_bytes(self.user, "H", dst, raw, append=False)
                return f"UAP BUILD OK! Saved H:/{stem}.UAP ({len(raw)}B)"

            if tool == "run_python":
                ok, out = _usvc10.run_sandboxed_python(str(args.get("code", "")))
                return ("OK:\n" if ok else "ERROR:\n") + out[:1500]

            if tool == "send_mail":
                if self.mail_store is None or not self.user:
                    return "UzeMail unavailable"
                self.mail_store.send_mail("unos-ai", self.user, str(args.get("subject", "UNOS AI Update")), str(args.get("body", "")))
                return "Sent UzeMail notification to your inbox!"

            return f"Unknown tool: {tool}"
        except Exception as exc:
            return f"Tool error ({tool}): {exc}"


class Agent80Session(_usvc2.Tui80Base):
    """80-Column Autonomous AI Builder Studio inside UNOS."""

    def __init__(self, send_raw_fn, get_user_fn, on_quit_fn, netfs=None, script_dir: pathlib.Path | None = None, mail_store=None):
        super().__init__(send_raw_fn, get_user_fn, on_quit_fn, bg=0x40, fg=0xFF)
        self._netfs = netfs
        self._script_dir = script_dir or pathlib.Path(__file__).resolve().parent
        self._mail_store = mail_store
        self.mode = "chat"  # "chat" | "prompts" | "config"
        self.log: collections.deque[str] = collections.deque(maxlen=80)
        self.prompt_in = ""
        self.busy = False
        self.p_sel = 0
        # Config fields
        self.cfg_prov_idx = 0
        self.cfg_model = _AGENT_PROVIDERS[0][2]
        self.cfg_base = _AGENT_PROVIDERS[0][3]
        self.cfg_key = ""
        self.cfg_field = 0  # 0=Provider, 1=Model, 2=BaseURL, 3=API Key
        self.messages: list[dict] = [{"role": "system", "content": _SYSTEM_PROMPT}]
        self._load_config()
        self.log.append("UNOS AI Agent Builder Studio (Build 11)")
        self.log.append("Tools: H:/ Files, avr-gcc Uzebox .UZE (Mode 1/3), vmcc .UAP, Python 3, Mail")
        if self._effective_creds()[2]:
            p, m, _, src = self._effective_creds()
            self.log.append(f"Ready! Provider: {p} ({m}) [{src}]")
        else:
            self.log.append("No API key set yet -> Press [F2] to configure Gemini/OpenAI/Anthropic/Ollama!")
        self.log.append("Tip: Press [F1] for starter builder prompts, or type your request below.")

    def _cfg_path(self) -> pathlib.Path | None:
        u = self._user()
        if not u or self._netfs is None:
            return None
        try:
            return self._netfs.user_root(u) / ".unos_agent.json"
        except Exception:
            return None

    def _load_config(self):
        p = self._cfg_path()
        env = _read_agent_env()
        if p and p.is_file():
            try:
                d = json.loads(p.read_text(encoding="utf-8", errors="ignore"))
                prov = str(d.get("provider", "gemini")).lower()
                for i, (pid, _, _, _) in enumerate(_AGENT_PROVIDERS):
                    if pid == prov:
                        self.cfg_prov_idx = i
                        break
                self.cfg_model = str(d.get("model") or _AGENT_PROVIDERS[self.cfg_prov_idx][2])
                self.cfg_base = str(d.get("base_url") or _AGENT_PROVIDERS[self.cfg_prov_idx][3])
                self.cfg_key = _dec_key_secret(str(d.get("api_key_enc", "")), env["secret"])
            except Exception:
                pass

    def _save_config(self):
        p = self._cfg_path()
        if not p:
            return False
        env = _read_agent_env()
        pid = _AGENT_PROVIDERS[self.cfg_prov_idx][0]
        data = {
            "provider": pid,
            "model": self.cfg_model.strip(),
            "base_url": self.cfg_base.strip(),
            "api_key_enc": _enc_key_secret(self.cfg_key.strip(), env["secret"]),
        }
        p.write_text(json.dumps(data), encoding="utf-8")
        return True

    def _effective_creds(self) -> tuple[str, str, str, str]:
        pid = _AGENT_PROVIDERS[self.cfg_prov_idx][0]
        if self.cfg_key.strip() or pid == "custom":
            return pid, self.cfg_model, self.cfg_key.strip(), "BYO Key"
        env = _read_agent_env()
        if env["key"] and _user_has_hosted_agent_perm(self._user()):
            return env["provider"], env["model"] or "gemini-2.5-flash", env["key"], "Hosted"
        return pid, self.cfg_model, "", "Unconfigured"

    def start(self):
        self.render(full=True)

    def _append_wrapped(self, text: str):
        for ln in text.splitlines() or [""]:
            for wl in _usvc2._wrap_text(ln, 76) or [""]:
                self.log.append(wl)

    def _run_prompt(self, user_prompt: str):
        if self.busy or not user_prompt.strip():
            return
        prov, model, key, src = self._effective_creds()
        self._append_wrapped(f"YOU> {user_prompt}")
        if not key and prov != "custom":
            self._append_wrapped("AI> Configure an API key first with [F2] (Gemini/OpenAI/Anthropic/Ollama).")
            if not self._user():
                self._append_wrapped("AI> Also sign in via Cmd Shell so I can save builds to your H:/ drive!")
            self.render(full=False)
            return

        self.busy = True
        self.messages.append({"role": "user", "content": user_prompt})
        if len(self.messages) > 20:
            self.messages = [self.messages[0]] + self.messages[-16:]
        self.log.append(f"[Thinking via {prov}/{model}...]")
        self.render(full=False)

        toolbox = AgentToolBox(self._user(), self._netfs, self._script_dir, self._mail_store)
        base_url = self.cfg_base if src == "BYO Key" else _read_agent_env()["base_url"]

        def _worker():
            try:
                for step in range(1, 9):
                    reply = call_llm_chat(prov, model, key, base_url, self.messages)
                    obj = _extract_json_obj(reply)
                    if obj is None:
                        self.messages.append({"role": "assistant", "content": reply})
                        self._append_wrapped(f"AI> {reply[:600]}")
                        break
                    if "done" in obj:
                        self.messages.append({"role": "assistant", "content": reply})
                        self._append_wrapped(f"AI> {obj['done']}")
                        break
                    tool = str(obj.get("tool", ""))
                    args = obj.get("args") or {}
                    th = str(obj.get("thought") or f"Step {step}: {tool}")
                    self._append_wrapped(f"  [{step}] {th[:72]}")
                    self.render(full=False)
                    res = toolbox.execute(tool, args)
                    self._append_wrapped(f"      -> {res.splitlines()[0][:70] if res else 'OK'}")
                    self.render(full=False)
                    self.messages.append({"role": "assistant", "content": reply})
                    self.messages.append({"role": "user", "content": f"Tool '{tool}' result:\n{res}"})
                else:
                    self._append_wrapped("AI> Reached 8-step limit; ask me to continue if needed.")
            except urllib.error.HTTPError as he:
                self._append_wrapped(f"API HTTP {he.code}: check your API key/model in [F2].")
            except Exception as exc:
                self._append_wrapped(f"Agent error: {str(exc)[:72]}")
            finally:
                self.busy = False
                self.render(full=False)

        threading.Thread(target=_worker, daemon=True).start()

    def render(self, full: bool = False):
        rows = [""] * 23
        if self.mode == "prompts":
            rows[0] = " UNOS AI AGENT -- QUICK BUILDER PROMPTS                                       "
            rows[1] = "=" * 80
            for i, p in enumerate(_QUICK_PROMPTS):
                mark = ">>" if i == self.p_sel else "  "
                rows[4 + i * 2] = f" {mark} [{i + 1}] {p[:72]}"
            rows[21] = "-" * 80
            rows[22] = " [Up/Dn] Select   [Enter] Run Prompt   [Esc] Back"
            self._emit_screen(rows, full=full)
            return

        if self.mode == "config":
            pid, plbl, _, _ = _AGENT_PROVIDERS[self.cfg_prov_idx]
            masked = ("*" * min(12, len(self.cfg_key))) + self.cfg_key[-4:] if len(self.cfg_key) > 4 else ("*" * len(self.cfg_key))
            rows[0] = " AI AGENT PROVIDER & ENCRYPTED API KEY CONFIG (Saved to H:/.unos_agent.json)  "
            rows[1] = "=" * 80
            rows[4] = f"  {'>' if self.cfg_field == 0 else ' '} Provider (L/R): < {plbl} ({pid}) >"
            rows[6] = f"  {'>' if self.cfg_field == 1 else ' '} Model         : {self.cfg_model}{'_' if self.cfg_field == 1 else ''}"
            rows[8] = f"  {'>' if self.cfg_field == 2 else ' '} Base URL      : {self.cfg_base[:56]}{'_' if self.cfg_field == 2 else ''}"
            rows[10] = f"  {'>' if self.cfg_field == 3 else ' '} API Key       : {masked}{'_' if self.cfg_field == 3 else ''}"
            rows[13] = "  API keys are encrypted at rest with HMAC-SHA256 CTR (never stored plaintext)."
            rows[14] = "  Admin-granted 'unos.agent' users can leave API Key blank to use hosted key."
            rows[21] = "-" * 80
            rows[22] = " [Tab/Up/Dn] Field  [Left/Right] Provider  [Enter] Save & Back  [Esc] Cancel"
            self._emit_screen(rows, full=full)
            return

        prov, mdl, key, src = self._effective_creds()
        st = "BUSY" if self.busy else (src if key or prov == "custom" else "NO KEY")
        rows[0] = f" UNOS AI AGENT | {prov[:6]}:{mdl[:18]:<18} | {st:<10} | [F1]Prompts [F2]Key [F6]Quit "
        rows[1] = "=" * 80
        vis = list(self.log)[-18:]
        for i, ln in enumerate(vis):
            rows[2 + i] = " " + ln[:78]
        rows[20] = "-" * 80
        rows[21] = f" ASK> {self.prompt_in}_"
        rows[22] = " Type goal & Enter | [F1]Starter Prompts  [F2]API Key Config  [F6]Quit"
        self._emit_screen(rows, full=full, cur=(21, min(79, 6 + len(self.prompt_in))))

    def on_key(self, k: int):
        if self.mode == "prompts":
            if k == 27:
                self.mode = "chat"
                self.render(full=True)
            elif k in _usvc2._KEY_UP and self.p_sel > 0:
                self.p_sel -= 1
                self.render(full=False)
            elif k in _usvc2._KEY_DOWN and self.p_sel + 1 < len(_QUICK_PROMPTS):
                self.p_sel += 1
                self.render(full=False)
            elif k in (10, 13) or (ord("1") <= k <= ord("4")):
                idx = (k - ord("1")) if (ord("1") <= k <= ord("4")) else self.p_sel
                self.mode = "chat"
                self.render(full=True)
                self._run_prompt(_QUICK_PROMPTS[idx % len(_QUICK_PROMPTS)])
            return

        if self.mode == "config":
            if k == 27:
                self.mode = "chat"
                self.render(full=True)
            elif k == 9 or k in _usvc2._KEY_DOWN:
                self.cfg_field = (self.cfg_field + 1) % 4
                self.render(full=False)
            elif k in _usvc2._KEY_UP:
                self.cfg_field = (self.cfg_field - 1) % 4
                self.render(full=False)
            elif self.cfg_field == 0 and (k in _usvc2._KEY_LEFT or k in _usvc2._KEY_RIGHT or k == 32):
                d = -1 if k in _usvc2._KEY_LEFT else 1
                self.cfg_prov_idx = (self.cfg_prov_idx + d) % len(_AGENT_PROVIDERS)
                _, _, self.cfg_model, self.cfg_base = _AGENT_PROVIDERS[self.cfg_prov_idx]
                self.render(full=False)
            elif k in (10, 13):
                saved = self._save_config()
                self.mode = "chat"
                self.log.append("Config saved (encrypted) to H:/.unos_agent.json!" if saved else "Config applied for this session (sign in to persist).")
                self.render(full=True)
            elif k in (8, 127):
                if self.cfg_field == 1: self.cfg_model = self.cfg_model[:-1]
                elif self.cfg_field == 2: self.cfg_base = self.cfg_base[:-1]
                elif self.cfg_field == 3: self.cfg_key = self.cfg_key[:-1]
                self.render(full=False)
            elif 32 <= k <= 126:
                ch = chr(k)
                if self.cfg_field == 1 and len(self.cfg_model) < 40: self.cfg_model += ch
                elif self.cfg_field == 2 and len(self.cfg_base) < 60: self.cfg_base += ch
                elif self.cfg_field == 3 and len(self.cfg_key) < 120: self.cfg_key += ch
                self.render(full=False)
            return

        if k == 0x13:  # F6 Quit
            self._quit()
            return
        if k == 0x0E:  # F1 Starter prompts
            self.mode = "prompts"
            self.render(full=True)
            return
        if k == 0x0F:  # F2 Config
            self.mode = "config"
            self.cfg_field = 0
            self.render(full=True)
            return
        if k in (10, 13):
            p = self.prompt_in
            self.prompt_in = ""
            self._run_prompt(p)
        elif k in (8, 127):
            self.prompt_in = self.prompt_in[:-1]
            self.render(full=False)
        elif 32 <= k <= 126 and len(self.prompt_in) < 70:
            self.prompt_in += chr(k)
            self.render(full=False)
