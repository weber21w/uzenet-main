#!/usr/bin/env python3
"""Real local TLS enrollment plus host-compiled UNTool validation.
Does not emulate the ESP ROM loader or prove physical flash/boot operation.
"""
import argparse
from pathlib import Path
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
SERVER = ROOT.parents[1]
sys.path[:0] = [str(SERVER / "uzenet-api"), str(SERVER / "uzenet-api/tests"), str(ROOT / "tools")]
import test_enrollment_ca_overlap_e2e as fixture
from build_uzenet_dependency import compose


def run(*args):
    subprocess.run([str(a) for a in args], cwd=ROOT, check=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--output", type=Path, default=SERVER / "build" / ("UNTool-provisioning-" + time.strftime("%Y%m%d-%H%M%S")))
    args = ap.parse_args()
    out = args.output.resolve(); out.mkdir(parents=True, exist_ok=False)
    runtime = out / "runtime"; enroll = out / "enrollment"
    fixture.create_runtime(runtime, "localhost", ca_days=30, server_days=30)
    fixture.create(enroll, "localhost", days=30, runtime_ca=runtime / "runtime-ca.crt")
    db = out / "accounts.db"
    store = fixture.AccountStore(str(db), fixture.PEPPER, scrypt_n=1024); store.initialize()
    _, code = store.create_invite("SETUPTEST", expires_seconds=3600)
    port = fixture.reserve_port(); proc = fixture.start(port, enroll, db, out / "bundles")
    try:
        fixture.wait_port(port, proc)
        response = fixture.request(port, enroll / "enroll-ca.crt", code)
        assert fixture.unpack_response(response)["status"] == 0
        assert fixture.request(port, enroll / "enroll-ca.crt", code) == response
        (out / "response.bin").write_bytes(response)
    finally:
        proc.terminate(); proc.wait(timeout=10)
    common = ["cc", "-std=gnu99", "-Wall", "-Wextra", "-Werror", "-ffunction-sections", "-Itests/fake", "-I."]
    parser = out / "parse-response"
    run(*common, "tests/uzenet_enroll_parser_test.c", "uzenet_enroll.c", "uzenet_cert.c", "-Wl,--gc-sections", "-o", parser)
    run(parser, out / "response.bin")
    image, dep, manifest = compose(SERVER / "custom-firmware")
    assert dep == (ROOT / "build/firmware/UZENET4.DEP").read_bytes()
    run(sys.executable, ROOT / "tools/build_sd_release.py", "--uze", ROOT / "default/UN_TOOL.UZE", "--ca", enroll / "UZCA.BIN", "--firmware-dependency", ROOT / "build/firmware/UZENET4.DEP", "--output", out / "SD-LOCAL-TEST")
    validator = out / "validate-release"
    run(*common, "tests/firmware_dependency_host_test.c", "esp_validate.c", "-o", validator)
    run(validator, out / "SD-LOCAL-TEST/UN_TOOL.UZE")
    ca_validator=out / "validate-embedded-ca"
    run(*common,"tests/uzenet_ca_host_test.c","uzenet_ca.c","-o",ca_validator)
    run(ca_validator,out / "SD-LOCAL-TEST/UN_TOOL.UZE")
    (out / "RESULT.txt").write_text("PASS: real TLS enrollment and retry; production C response/PKI validation; factory composition and actual release CRC validation. Host UART/flash tests run separately. No hardware flash/boot tested. SD trust roots are local test only.\n")
    print("PASS: local provisioning checks:", out)


if __name__ == "__main__":
    main()
