#!/usr/bin/env python3
"""Tests for ci_publish_release.py against a fake GitHub that fails on demand.

Nothing here contacts GitHub. Each scenario is run once without errors to count
its calls, then again with an error at every one of those calls.
"""
import contextlib
import hashlib
import io
import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

import ci_publish_release as pub

OLD, NEW = "a" * 40, "b" * 40
TAG = "game-latest"
ROM = "GAME.UZE"
OLD_ROM, NEW_ROM = b"UZEBOX old", b"UZEBOX new, longer"
REAL_RUN = subprocess.run


class FakeGitHub:
    """Enough of GitHub behind the `gh` command for the publish script.

    errors maps a call number (from 1) to what goes wrong:
      before   HTTP 500, nothing was changed
      after    HTTP 500, although the change was made
      starter  HTTP 502 during an upload, leaving an incomplete file listed
      hang     no answer
    or to (status, message). broken_from makes every call from that number fail.
    """

    def __init__(self, errors=None, broken_from=None):
        self.tags, self.release = {}, None
        self.errors, self.broken_from = errors or {}, broken_from
        self.calls, self.next_id = [], 1
        self.gaps = 0  # calls after which the ROM could not be downloaded
        self.had_rom = False

    def add(self, name, data, state="uploaded"):
        if any(a["name"] == name for a in self.release["assets"]):
            return self.fail(422, "Validation Failed: already_exists")
        self.release["assets"].append({
            "id": self.next_id, "name": name, "state": state, "size": len(data),
            "digest": f"sha256:{hashlib.sha256(data).hexdigest()}", "data": data,
        })
        self.next_id += 1
        return 0, "", ""

    def files(self):
        return {a["name"]: a["data"] for a in self.release["assets"] if a["state"] == "uploaded"}

    @staticmethod
    def fail(status, message="Internal Server Error"):
        return 1, "", f"gh: {message} (HTTP {status})"

    def run(self, argv, input=None, timeout=None, **_):
        self.calls.append(" ".join(argv[1:5]))
        n = len(self.calls)
        error = self.errors.get(n)
        if self.broken_from and n >= self.broken_from:
            error = "before"
        if error == "hang":
            raise subprocess.TimeoutExpired(argv, timeout)
        if error == "before":
            result = self.fail(500)
        elif isinstance(error, tuple):
            result = self.fail(*error)
        else:
            result = self.answer(argv[1:], json.loads(input) if input else None, error == "starter")
            if error == "after":
                result = self.fail(500)
        present = bool(self.release) and ROM in self.files()
        self.gaps += self.had_rom and not present
        self.had_rom |= present
        return subprocess.CompletedProcess(argv, *result)

    def answer(self, args, body, starter):
        if args[:2] == ["release", "upload"]:
            assert args[2] == TAG and "--clobber" not in args
            f = Path(args[3])
            if starter:
                self.add(f.name, b"", "starter")
                return self.fail(502, "Bad Gateway")
            return self.add(f.name, f.read_bytes())
        assert args[0] == "api"
        args = args[1:]
        method = "GET"
        if args[0] == "--method":
            method, args = args[1], args[2:]
        path = args[0].split("?")[0]
        assert path.startswith("repos/o/r/"), path
        path = path[len("repos/o/r/"):]
        show = lambda x: (0, json.dumps(x), "")
        public = lambda: {k: v for k, v in self.release.items() if k != "assets"}
        listing = lambda: [{k: v for k, v in a.items() if k != "data"} for a in self.release["assets"]]

        if path == f"git/ref/tags/{TAG}" and method == "GET":
            return show({"object": {"sha": self.tags[TAG]}}) if TAG in self.tags else self.fail(404, "Not Found")
        if path == "git/refs" and method == "POST":
            if TAG in self.tags:
                return self.fail(422, "Reference already exists")
            self.tags[body["ref"].split("/")[-1]] = body["sha"]
            return show({})
        if path == f"git/refs/tags/{TAG}" and method == "PATCH":
            assert body["force"]
            self.tags[TAG] = body["sha"]
            return show({})
        if path == f"releases/tags/{TAG}" and method == "GET":
            return show(public()) if self.release else self.fail(404, "Not Found")
        if path == "releases" and method == "POST":
            if self.release:
                return self.fail(422, "Validation Failed: already_exists")
            assert body["make_latest"] == "false"
            self.tags.setdefault(body["tag_name"], body["target_commitish"])
            self.release = {"id": 7, "name": body["name"], "body": body["body"],
                            "prerelease": body["prerelease"], "assets": []}
            return show(public())
        if path == "releases/7/assets" and method == "GET":
            return show(listing())
        if path == "releases/7" and method == "PATCH":
            assert set(body) == {"name", "body", "make_latest"} and body["make_latest"] == "false"
            self.release.update(name=body["name"], body=body["body"])
            return show(public())
        if path.startswith("releases/assets/"):
            found = [a for a in self.release["assets"] if a["id"] == int(path.split("/")[-1])]
            if not found:
                return self.fail(404, "Not Found")
            if method == "DELETE":
                self.release["assets"].remove(found[0])
                return 0, "", ""
            if method == "PATCH":
                if any(a["name"] == body["name"] for a in self.release["assets"]):
                    return self.fail(422, "Validation Failed: already_exists")
                found[0]["name"] = body["name"]
                return show({})
        raise AssertionError(f"unexpected call {method} {path}")


class PublishTest(unittest.TestCase):
    def setUp(self):
        d = tempfile.TemporaryDirectory()
        self.addCleanup(d.cleanup)
        self.dir = Path(d.name)
        self.waits = []

    def hub(self, scenario, **kw):
        """A fake GitHub in the state that the scenario starts from."""
        hub = FakeGitHub(**kw)
        if scenario != "first release":
            hub.tags[TAG] = OLD
            hub.release = {"id": 7, "name": "Game", "body": f"from {OLD}", "prerelease": True, "assets": []}
            rom = NEW_ROM if scenario == "same ROM" else OLD_ROM
            if scenario != "no files":  # what the old workflow left behind
                hub.add(ROM, rom)
                hub.add("build.json", OLD.encode())
            hub.add("extra.txt", b"not ours")
            hub.had_rom = ROM in hub.files()
        return hub

    def publish(self, hub, **kw):
        files = {ROM: NEW_ROM, "build.json": NEW.encode()}
        for name, data in files.items():
            (self.dir / name).write_bytes(data)
        args = dict(repo="o/r", tag=TAG, commit=NEW, title="Game", notes=f"from {NEW}\n",
                    files=[self.dir / name for name in files], prerelease=True)
        out = io.StringIO()
        with mock.patch.object(pub.subprocess, "run", hub.run), \
                mock.patch.object(pub.time, "sleep", self.waits.append), \
                contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            code = pub.publish(**{**args, **kw})
        self.output = out.getvalue()
        return code

    def check_done(self, hub, scenario, tag=NEW):
        want = {ROM: NEW_ROM, "build.json": NEW.encode()}
        if scenario != "first release":
            want["extra.txt"] = b"not ours"
        self.assertEqual(hub.files(), want)
        self.assertEqual(len(hub.release["assets"]), len(want), "incomplete file left behind")
        self.assertEqual(hub.release["body"].strip(), f"from {NEW}")
        self.assertEqual(hub.tags[TAG], tag)
        self.assertTrue(hub.release["prerelease"])

    SCENARIOS = ("first release", "same ROM", "new ROM", "no files")

    def test_without_errors(self):
        for scenario in self.SCENARIOS:
            with self.subTest(scenario):
                hub = self.hub(scenario)
                self.assertEqual(self.publish(hub), 0)
                self.check_done(hub, scenario)
                self.assertEqual(self.waits, [])

    def test_second_run_changes_nothing(self):
        hub = self.hub("new ROM")
        self.publish(hub)
        hub.calls.clear()
        self.assertEqual(self.publish(hub), 0)
        self.assertFalse([c for c in hub.calls if "--method" in c or "upload" in c])

    def test_one_error_anywhere(self):
        for scenario in self.SCENARIOS:
            clean = self.hub(scenario)
            self.publish(clean)
            for n in range(1, len(clean.calls) + 1):
                kinds = ["before", "after", "hang"]
                if "upload" in clean.calls[n - 1]:
                    kinds.append("starter")
                for kind in kinds:
                    with self.subTest(scenario, call=clean.calls[n - 1], kind=kind):
                        hub = self.hub(scenario, errors={n: kind})
                        self.assertEqual(self.publish(hub), 0, self.output)
                        self.check_done(hub, scenario)

    def test_two_errors_anywhere(self):
        for scenario in self.SCENARIOS:
            clean = self.hub(scenario)
            self.publish(clean)
            last = len(clean.calls)
            for n in range(1, last + 1):
                for m in range(n + 1, last + 8):
                    for kinds in (("before", "after"), ("after", "before"), ("after", "after")):
                        hub = self.hub(scenario, errors=dict(zip((n, m), kinds)))
                        self.assertEqual(self.publish(hub), 0, (scenario, n, m, kinds, self.output))
                        self.check_done(hub, scenario)

    def test_unchanged_rom_is_always_available(self):
        clean = self.hub("same ROM")
        self.publish(clean)
        self.assertEqual(clean.gaps, 0)
        for n in range(1, len(clean.calls) + 1):
            for kind in ("before", "after"):
                hub = self.hub("same ROM", errors={n: kind})
                self.publish(hub)
                self.assertEqual(hub.gaps, 0, (n, kind))

    def test_lasting_outage(self):
        """GitHub stops working at call n: give up, then a re-run finishes."""
        for scenario in self.SCENARIOS:
            clean = self.hub(scenario)
            self.publish(clean)
            missing = []
            for n in range(1, len(clean.calls) + 1):
                hub = self.hub(scenario, broken_from=n)
                self.waits.clear()
                self.assertEqual(self.publish(hub), 1)
                self.assertEqual(self.waits, list(pub.WAITS))
                self.assertIn("::error::game-latest was not fully published", self.output)
                if scenario in ("same ROM", "new ROM") and ROM not in hub.files():
                    missing.append(clean.calls[n - 1])
                    self.assertIn(NEW_ROM, hub.files().values(), "no copy left to restore from")
                hub.broken_from = None
                self.assertEqual(self.publish(hub), 0)
                self.check_done(hub, scenario)
            # Only an outage exactly between delete and rename can leave a gap.
            self.assertEqual(len(missing), 1 if scenario == "new ROM" else 0, missing)

    def test_no_permission_fails_at_once(self):
        for status in (401, 403):
            hub = self.hub("new ROM", errors={2: (status, "Resource not accessible by integration")})
            self.assertEqual(self.publish(hub), 1)
            self.assertEqual((len(hub.calls), self.waits), (2, []))

    def test_rate_limit_is_retried(self):
        for status in (403, 429):
            self.waits.clear()
            hub = self.hub("new ROM", errors={2: (status, "You have exceeded a secondary rate limit")})
            self.assertEqual(self.publish(hub), 0)
            self.assertEqual(self.waits, [2])

    def test_error_is_not_taken_for_a_missing_release(self):
        clean = self.hub("new ROM")
        self.publish(clean)
        n = next(i for i, c in enumerate(clean.calls, 1) if "releases/tags" in c)
        hub = self.hub("new ROM", errors={n: "before"})
        self.publish(hub)
        self.assertFalse([c for c in hub.calls if c.endswith("POST repos/o/r/releases")])

    def test_keep_tag(self):
        hub = self.hub("new ROM")
        self.assertEqual(self.publish(hub, keep_tag=True), 0)
        self.check_done(hub, "new ROM", tag=OLD)
        hub = self.hub("first release")
        self.assertEqual(self.publish(hub, keep_tag=True), 0)
        self.check_done(hub, "first release")

    def test_command_line_with_a_gh_program(self):
        """The real command line, with a small `gh` program on PATH."""
        fake = self.dir / "gh"
        fake.write_text(f"""#!{sys.executable}
import sys
from pathlib import Path
count = Path({str(self.dir / 'count')!r})
n = int(count.read_text()) + 1 if count.exists() else 1
count.write_text(str(n))
assert sys.argv[1:] == ["api", "repos/o/r/x?ref=1", "--jq", ".a | .b"], sys.argv
if n == 1:
    print("partial output"); print("gh: Server Error (HTTP 500)", file=sys.stderr); sys.exit(1)
print("value")
""")
        fake.chmod(0o755)
        script = Path(pub.__file__).resolve()
        code = f"import sys,runpy,time; time.sleep=lambda s:None; sys.argv=sys.argv[1:]; runpy.run_path(sys.argv[0], run_name='__main__')"
        p = REAL_RUN([sys.executable, "-c", code, str(script), "read", "repos/o/r/x?ref=1", "--jq", ".a | .b"],
                     env={**os.environ, "PATH": f"{self.dir}:{os.environ['PATH']}"},
                     capture_output=True, text=True)
        self.assertEqual((p.returncode, p.stdout), (0, "value\n"), p.stderr)
        self.assertIn("HTTP 500", p.stderr)


if __name__ == "__main__":
    unittest.main()
