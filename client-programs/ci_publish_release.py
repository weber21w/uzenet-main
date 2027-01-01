#!/usr/bin/env python3
"""Publish a rolling "-latest" GitHub Release so that GitHub errors do no harm.

`gh release upload --clobber` deletes the old file before it uploads the new
one. One HTTP 500 in between leaves a public download with no file. This script
works towards the wanted state instead: every attempt reads what the release
holds now and does only what is still missing, so an attempt can stop anywhere
and the next one (or a re-run of the job) carries on.

- A file that is already published with the same SHA-256 is not touched.
- A new file is uploaded under a temporary name first. Only then is the old one
  deleted and the new one renamed.
- The release is read again at the end, and the job fails if a file is missing.

The notes and build.json name the source commit, so they are updated even when
the ROM is unchanged.

Uses the `gh` command with GH_TOKEN and GH_REPO from the environment.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

# Seconds before each further attempt. The first is short because a failure
# between delete and rename leaves the download missing until the next attempt.
WAITS = (2, 5, 10, 20, 40, 60)
CALL_TIMEOUT = 60
TEMP_NAME = re.compile(r"^new-\d+-(.+)$")


class GhError(Exception):
    def __init__(self, what, message, status=None):
        super().__init__(f"{what}: {message}")
        self.status = status
        # A bad token or a missing permission does not heal. GitHub also answers
        # 403 for rate limits, and those do.
        limited = "rate limit" in message.lower()
        self.permanent = status == 401 or (status == 403 and not limited)


def gh(*args, body=None):
    """Run gh once and return its standard output."""
    what = "gh " + " ".join(args[:4])
    if body is not None:
        args += ("--input", "-")
    try:
        p = subprocess.run(
            ["gh", *args],
            input=None if body is None else json.dumps(body),
            stdin=subprocess.DEVNULL if body is None else None,
            capture_output=True,
            text=True,
            timeout=CALL_TIMEOUT,
        )
    except subprocess.TimeoutExpired:
        raise GhError(what, f"no answer within {CALL_TIMEOUT} s") from None
    if p.returncode:
        message = p.stderr.strip() or f"exit code {p.returncode}"
        status = re.search(r"\bHTTP (\d{3})\b", message)
        raise GhError(what, message, int(status.group(1)) if status else None)
    return p.stdout


def retry(action):
    """Call action until it succeeds, with growing waits and a fixed limit."""
    for wait in (*WAITS, None):
        try:
            return action()
        except GhError as e:
            if e.permanent or wait is None:
                raise
            print(f"{e}\nTrying again in {wait} s.", file=sys.stderr, flush=True)
            time.sleep(wait)


def get(path):
    """Return the decoded JSON, or None if GitHub says it does not exist."""
    try:
        return json.loads(gh("api", path))
    except GhError as e:
        if e.status == 404:
            return None
        raise


def sha256(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


class Publisher:
    def __init__(self, repo, tag, commit, title, notes, files, prerelease=False, keep_tag=False):
        self.base = f"repos/{repo}"
        self.tag = tag
        self.commit = commit
        self.title = title
        self.notes = notes
        self.files = {Path(f).name: Path(f) for f in files}
        self.digests = {name: sha256(f) for name, f in self.files.items()}
        self.prerelease = prerelease
        self.keep_tag = keep_tag
        self.attempt = 0
        self.notes_done = False

    def matches(self, name, asset):
        """True if this asset is complete and holds the wanted bytes."""
        return (
            asset["state"] == "uploaded"
            and asset["size"] == self.files[name].stat().st_size
            and asset.get("digest") == f"sha256:{self.digests[name]}"
        )

    def move_tag(self):
        ref = get(f"{self.base}/git/ref/tags/{self.tag}")
        if ref is None:
            gh("api", "--method", "POST", f"{self.base}/git/refs",
               body={"ref": f"refs/tags/{self.tag}", "sha": self.commit})
        elif ref["object"]["sha"] != self.commit:
            gh("api", "--method", "PATCH", f"{self.base}/git/refs/tags/{self.tag}",
               body={"sha": self.commit, "force": True})

    def release(self):
        found = get(f"{self.base}/releases/tags/{self.tag}")
        if found is None:
            found = json.loads(gh("api", "--method", "POST", f"{self.base}/releases", body={
                "tag_name": self.tag,
                "target_commitish": self.commit,
                "name": self.title,
                "body": self.notes,
                "prerelease": self.prerelease,
                "make_latest": "false",
            }))
        return found

    def assets(self, release_id):
        return json.loads(gh("api", f"{self.base}/releases/{release_id}/assets?per_page=100"))

    def delete(self, asset):
        try:
            gh("api", "--method", "DELETE", f"{self.base}/releases/assets/{asset['id']}")
        except GhError as e:
            if e.status != 404:  # 404: an earlier attempt deleted it after all
                raise

    def upload(self, name, release_id):
        """Upload under a temporary name and return the new asset."""
        temp = f"new-{self.attempt}-{name}"
        with tempfile.TemporaryDirectory() as d:
            shutil.copyfile(self.files[name], Path(d) / temp)
            gh("release", "upload", self.tag, str(Path(d) / temp))
        for asset in self.assets(release_id):
            if asset["name"] == temp and self.matches(name, asset):
                return asset
        raise GhError(f"upload of {name}", "GitHub does not list the complete file")

    def put_file(self, name, release_id, assets):
        current = [a for a in assets if a["name"] == name]
        if any(self.matches(name, a) for a in current):
            return
        ready = [a for a in assets
                 if (m := TEMP_NAME.match(a["name"])) and m[1] == name and self.matches(name, a)]
        new = ready[0] if ready else self.upload(name, release_id)
        for old in current:
            self.delete(old)
        gh("api", "--method", "PATCH", f"{self.base}/releases/assets/{new['id']}",
           body={"name": name})
        print(f"{self.tag}: replaced {name}", flush=True)

    def converge(self):
        self.attempt += 1
        if not self.keep_tag:
            self.move_tag()
        release = self.release()
        for name in self.files:
            self.put_file(name, release["id"], self.assets(release["id"]))
        if not self.notes_done:
            same = (release["name"] == self.title
                    and (release["body"] or "").split() == self.notes.split())
            if not same:
                gh("api", "--method", "PATCH", f"{self.base}/releases/{release['id']}",
                   body={"name": self.title, "body": self.notes, "make_latest": "false"})
            self.notes_done = True
        assets = self.assets(release["id"])
        for asset in assets:
            if (m := TEMP_NAME.match(asset["name"])) and m[1] in self.files:
                self.delete(asset)
        missing = [name for name in self.files
                   if not any(a["name"] == name and self.matches(name, a) for a in assets)]
        if missing:
            raise GhError(self.tag, f"the release does not hold the new {', '.join(missing)}")


def publish(**kw):
    publisher = Publisher(**kw)
    try:
        retry(publisher.converge)
    except GhError as e:
        print(f"::error::{kw['tag']} was not fully published. Re-run this job to finish it. "
              + " ".join(str(e).split()), flush=True)
        return 1
    print(f"{kw['tag']}: published and checked {', '.join(publisher.files)}", flush=True)
    return 0


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = ap.add_subparsers(dest="cmd", required=True)

    r = sub.add_parser("read", help="run 'gh api' for a read, with retries")
    r.add_argument("args", nargs=argparse.REMAINDER)

    p = sub.add_parser("publish", help="create or update a rolling release")
    p.add_argument("--tag", required=True)
    p.add_argument("--title", required=True)
    p.add_argument("--notes-file", required=True)
    p.add_argument("--commit", default=os.environ.get("SOURCE_COMMIT"))
    p.add_argument("--prerelease", action="store_true", help="only used when creating the release")
    p.add_argument("--keep-tag", action="store_true", help="do not move an existing tag")
    p.add_argument("files", nargs="+")

    args = ap.parse_args(argv)
    if args.cmd == "read":
        try:
            sys.stdout.write(retry(lambda: gh("api", *args.args)))
        except GhError as e:
            print(f"::error::{' '.join(str(e).split())}", file=sys.stderr)
            return 1
        return 0
    repo = os.environ.get("GH_REPO")
    if not repo or not args.commit:
        ap.error("GH_REPO and --commit (or SOURCE_COMMIT) are required")
    return publish(repo=repo, tag=args.tag, commit=args.commit, title=args.title,
                   notes=Path(args.notes_file).read_text(), files=args.files,
                   prerelease=args.prerelease, keep_tag=args.keep_tag)


if __name__ == "__main__":
    sys.exit(main())
