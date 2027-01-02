#!/usr/bin/env python3
"""Compare numeric NMI queue accounting against original-ROM observations."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import zlib

HERE = Path(__file__).resolve().parent


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--build", type=Path, required=True)
    p.add_argument("--sanitize", action="store_true")
    a = p.parse_args()
    out = a.build.resolve()
    out.mkdir(parents=True, exist_ok=True)
    manifest = json.loads((HERE / "reference.json").read_text())
    flags = ["-std=c11", "-O1", "-Wall", "-Wextra", "-Werror"]
    if a.sanitize:
        flags += ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
    binary = out / "check_transfers"
    subprocess.run(["cc", *flags, str(HERE / "transfer_queue.c"),
                    str(HERE / "check_transfers.c"), "-o", str(binary)], check=True)
    environment = dict(os.environ)
    if a.sanitize:
        options = environment.get("ASAN_OPTIONS", "")
        environment["ASAN_OPTIONS"] = options + (":" if options else "") + "detect_leaks=0"
    cases = {}
    for name, provenance in manifest["fixtures"].items():
        packed = (HERE / provenance["file"]).read_bytes()
        assert hashlib.sha256(packed).hexdigest() == provenance["sha256"]
        raw = zlib.decompress(packed)
        assert hashlib.sha256(raw).hexdigest() == provenance["uncompressed_sha256"]
        fixture = out / (name + ".bin")
        fixture.write_bytes(raw)
        clock_packed = (HERE / provenance["clock_file"]).read_bytes()
        assert hashlib.sha256(clock_packed).hexdigest() == provenance["clock_sha256"]
        clock_raw = zlib.decompress(clock_packed)
        assert hashlib.sha256(clock_raw).hexdigest() == provenance["clock_uncompressed_sha256"]
        clock_fixture = out / (name + "-clock.bin")
        clock_fixture.write_bytes(clock_raw)
        r = subprocess.run([str(binary), str(fixture), str(clock_fixture)], capture_output=True,
                           text=True, env=environment)
        (out / (name + ".stderr")).write_text(r.stderr)
        result = json.loads(r.stdout) if r.stdout else {"passed": False, "exit_code": r.returncode}
        result["passed"] = bool(not r.returncode and result.get("passed"))
        assert result.get("cases") == provenance["cases"], (name, result, r.stderr)
        assert result.get("latency_cases") == provenance["clock_cases"], (name, result, r.stderr)
        cases[name] = result
    result = dict(
        passed=all(c["passed"] for c in cases.values()),
        cases=cases, total_cases=sum(c["cases"] for c in cases.values()),
        total_state_mismatches=sum(c["state_mismatches"] for c in cases.values()),
        total_clock_mismatches=sum(c["clock_mismatches"] for c in cases.values()),
        source_sha256={name: hashlib.sha256((HERE / name).read_bytes()).hexdigest()
                       for name in ["transfer_queue.c", "transfer_queue.h",
                                    "check_transfers.c", "check_transfers.py"]},
        reference_manifest_sha256=hashlib.sha256((HERE / "reference.json").read_bytes()).hexdigest(),
        sanitizers=["address", "undefined"] if a.sanitize else [],
        natural_workload_queue_states_supplied=True,
        controlled_boundary_fixture_included=True,
        initial_state_and_descriptor_workload_supplied_per_case=True,
        phase_local_reference_clock_prediction=True,
        elapsed_clock_unit="original_system_master_cycles",
        runtime_schedule_prediction=False,
        whole_match_gameplay_parity_certified=False,
        scope="Exact final head, budget, palette-length, OAM-ready, raster, refresh phase, field "
              "bit and elapsed master cycles for the original NMI transfer-drain component. "
              "Descriptor workloads and initial state are supplied per observation; no complete "
              "NMI, continuous gameplay scheduling or ESP8266 performance claim."
    )
    (out / "transfer-check.json").write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result, indent=2))
    assert result["passed"]


if __name__ == "__main__":
    main()
