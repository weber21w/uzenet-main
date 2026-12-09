#!/usr/bin/env python3
from pathlib import Path
import subprocess
import shutil
import tempfile
import os

ROOT = Path(__file__).resolve().parents[1]
deps = {
    line.strip()
    for line in (ROOT / "dependencies.txt").read_text().splitlines()
    if line.strip() and not line.lstrip().startswith("#")
}
for package in ("xorriso", "curl", "python3", "magic-wormhole", "libsqlite3-dev"):
    assert package in deps, f"missing build/release dependency: {package}"

help_text = subprocess.check_output(
    [str(ROOT / "make-all.sh"), "--help"], text=True
)
assert "--install-deps" in help_text
assert "--check-deps" in help_text
assert "magic-wormhole" in help_text
print("PASS: build-all includes ISO dependencies and magic-wormhole")

# Exercise discovery and failure propagation without compiling real services.
with tempfile.TemporaryDirectory(prefix="uzenet-build-contract-") as directory:
    # Do not inherit the outer make's SUBDIRS or jobserver settings.
    make_env = {key: value for key, value in os.environ.items()
                if key not in ("MAKEFLAGS", "MFLAGS", "MAKEOVERRIDES", "SUBDIRS", "WITH_OPTIONAL", "CONTINUE")}
    root = Path(directory)
    for name in ("Makefile", "make-all.sh"):
        shutil.copy2(ROOT / name, root / name)
    for name in ("uzenet-ok", "uzenet-bad", "uzenet-radio.before-info", "uzenet-phone"):
        service = root / name
        service.mkdir()
        recipe = "\t@echo visited-" + name + "\n" + ("\t@exit 1\n" if name == "uzenet-bad" else "")
        (service / "Makefile").write_text(
            ".PHONY: all test\nall:\n" + recipe + "test:\n" + recipe
        )
    names = subprocess.check_output(["make", "-s", "dirs"], cwd=root, text=True, env=make_env).split()
    assert set(names) == {"uzenet-ok", "uzenet-bad"}, names
    optional = subprocess.check_output(
        ["make", "-s", "dirs", "WITH_OPTIONAL=1"], cwd=root, text=True, env=make_env
    ).split()
    assert "uzenet-phone" in optional and "uzenet-radio.before-info" not in optional
    for target in ("all", "test"):
        run = subprocess.run(
            ["make", "-s", target, "CONTINUE=1"], cwd=root, text=True, capture_output=True, env=make_env
        )
        assert run.returncode != 0 and "visited-uzenet-ok" in run.stdout, run
    # The wrapper must resolve its own root when called from elsewhere.
    run = subprocess.run([str(root / "make-all.sh")], cwd="/tmp", capture_output=True, env=make_env)
    assert run.returncode != 0 and b"visited-uzenet-bad" in run.stdout, run
print("PASS: supported service discovery, optional opt-in, wrapper cwd and failure status")
