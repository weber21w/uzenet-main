#!/usr/bin/env python3
"""Strictly evaluate the isolated timing candidate; never modify production source."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import zlib

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]


def sha(data):
    return hashlib.sha256(data).hexdigest()


def once(source, old, new):
    if source.count(old) != 1:
        raise ValueError(f"Candidate instrumentation anchor changed: {old!r}")
    return source.replace(old, new, 1)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--build", type=Path, required=True)
    p.add_argument("--source", type=Path, help="Use a supplied candidate instead of the bundled patch")
    p.add_argument("--exact-sprites", action="store_true", help="Ablate the piecewise cost estimate with exact numeric headers")
    p.add_argument("--continue-after-divergence", action="store_true", help="Explore later unpaired trajectories; not parity evidence")
    p.add_argument("--expect-divergence", action="store_true", help="Succeed only when the known unqualified candidate is rejected")
    a = p.parse_args()
    out = a.build.resolve()
    out.mkdir(parents=True, exist_ok=True)
    provenance = json.loads((HERE / "candidate-provenance.json").read_text())
    deployed = ROOT / "src/native/game.c"
    baseline_info = provenance["baseline_source_snapshot"]
    packed_baseline = (HERE / baseline_info["file"]).read_bytes()
    assert sha(packed_baseline) == baseline_info["sha256"], "Frozen baseline archive changed"
    frozen_baseline = zlib.decompress(packed_baseline)
    assert sha(frozen_baseline) == baseline_info["uncompressed_sha256"] == provenance["baseline_game_sha256"]
    base = out / "baseline-game.c"
    base.write_bytes(frozen_baseline)
    candidate = out / "candidate.c"
    if a.source:
        candidate.write_bytes(a.source.read_bytes())
    else:
        assert sha(base.read_bytes()) == provenance["baseline_game_sha256"]
        subprocess.run(["patch", "--batch", "--forward", "-o", str(candidate),
                        str(base), str(HERE / "candidate.patch")], check=True,
                       stdout=subprocess.PIPE)
        assert sha(candidate.read_bytes()) == provenance["candidate_game_sha256"]
    source_hash = sha(candidate.read_bytes())
    source = candidate.read_text()
    if a.exact_sprites:
        rows = provenance["sprite_metadata"]["rows"]
        start = source.index("static void native_spr_info(")
        end = source.index("static void native_sc_touch(", start)
        table = "static const uint16_t exact_sprite_info[976][2]={" + ",".join(
            "{%u,%u}" % tuple(row) for row in rows) + "};\n"
        function = """static void native_spr_info(uint16_t f,uint8_t *p,uint16_t *d){
 if(f>=976){*p=0;*d=0;return;}
 *p=exact_sprite_info[f][0];*d=exact_sprite_info[f][1];
}
"""
        source = source[:start] + table + function + source[end:]
    # The fifth physical-pad detector sample is an external input too. The
    # deployed transport remains four-player; no gameplay result is injected.
    source = once(source, "i<4?input16(i*2):0;", "i<4?input16(i*2):replay_fifth_pad;")
    source = once(source, "    native_cost_setvideo();\n}",
                  "    native_cost_setvideo();\n    nhl_beam_phase_end();\n}")
    for old, new in [
        ("    native_advance_cyc(1220u);\n    ReadPads();",
         "    nhl_beam_trace(1);\n    native_advance_cyc(1220u);\n    ReadPads();"),
        ("    UpdateBenchCheer();periodicevents();updateplayers();",
         "    nhl_beam_trace(2);UpdateBenchCheer();nhl_beam_trace(3);periodicevents();nhl_beam_trace(4);updateplayers();nhl_beam_trace(5);"),
        ("    if(native_timing_on){\n        uint16_t freed=0;",
         "    if(native_timing_on){\n        nhl_beam_trace(6);uint16_t freed=0;"),
        ("    checkwindow();\n    if(native_timing_on){",
         "    nhl_beam_trace(7);checkwindow();\n    nhl_beam_trace(8);if(native_timing_on){"),
        ("    native_cost_setvideo();\n    nhl_beam_phase_end();",
         "    nhl_beam_trace(9);native_cost_setvideo();\n    nhl_beam_trace(10);nhl_beam_phase_end();"),
    ]:
        source = once(source, old, new)
    instrumented = out / "instrumented.c"
    instrumented.write_text("void nhl_beam_trace(unsigned);\nvoid nhl_beam_phase_end(void);\n"
                            "extern unsigned short replay_fifth_pad;\n" + source)
    initial = provenance["initial_cache"]["active"]
    assert initial == provenance["initial_cache"]["idle"]
    frames = ",".join(map(str, initial["frames"]))
    life = ",".join(map(str, initial["life"]))
    wrapper = out / "wrapper.c"
    wrapper.write_text(
        "int __flash_read(unsigned,void*,unsigned);\n#define main nhl_native_main\n#include "
        + json.dumps(str(instrumented)) + "\n"
        + "void beam_warm_cache_from_g(void){uint16_t f[]={" + frames
        + "};uint8_t u[]={" + life + "};native_sc_count=" + str(len(initial["frames"]))
        + ";memcpy(native_sc_frame,f,sizeof(f));memcpy(native_sc_life,u,sizeof(u));"
        + "native_dma_bytes=" + str(initial["dma_bytes"]) + ";native_oam_ready="
        + str(initial["oam_ready"]) + ";}\n"
        + "void beam_step_zero(void){native_timing_on=0;UpdateBenchCheer();periodicevents();"
        + "updateplayers();checkwindow();showcrowd();g.sflags&=(uint16_t)~sf2refref;}\n"
        + "void beam_step_one(void){native_timing_on=1;native_game_step(0);native_timing_on=0;}\n"
    )
    binary = out / "check_prediction"
    subprocess.run(["cc", "-std=c11", "-O1", "-fwrapv", "-I" + str(ROOT / "src/native"),
                    str(HERE / "check_prediction.c"), str(wrapper), "-lm", "-o", str(binary)],
                   check=True)
    cases = {}
    for key, fixture in [("active", "stream-timing"), ("idle", "idle-timing")]:
        reference = json.loads((ROOT / "tests/fixtures" / (fixture + "-reference.json")).read_text())
        packed = (ROOT / "tests/fixtures" / (fixture + ".zlib")).read_bytes()
        assert sha(packed) == reference["fixture_sha256"]
        raw = out / (key + ".bin")
        raw.write_bytes(zlib.decompress(packed))
        environment = dict(os.environ)
        environment.pop("NHL_TIMING_CONTINUE", None)
        if a.continue_after_divergence:
            environment["NHL_TIMING_CONTINUE"] = "1"
        environment["NH47_STAGE_TRACE"] = str(out / (key + "-stages.csv"))
        r = subprocess.run([str(binary), str(ROOT / "assets/model-ro.bin"), str(raw),
                            str(provenance["initial_beam_cycles"][key])], capture_output=True,
                           text=True, env=environment)
        (out / (key + ".stderr")).write_text(r.stderr)
        if r.returncode not in (0, 1) or not r.stdout:
            raise RuntimeError(f"{key}: harness failed ({r.returncode}): {r.stderr}")
        cases[key] = json.loads(r.stdout)
        if cases[key]["initialization_mismatches"]:
            raise RuntimeError(f"{key}: initial state did not match; no valid paired comparison")
        cases[key]["reference_fixture_sha256"] = reference["fixture_sha256"]
    strict = all(c["first_state_diff_step"] < 0 and not c["model_fault"] and
                 c["period_completed"] for c in cases.values())
    result = dict(strict_state_parity_passed=strict, candidate_source_sha256=source_hash,
                  baseline_game_sha256=provenance["baseline_game_sha256"],
                  current_game_sha256=sha(deployed.read_bytes()),
                  historical_baseline_source_frozen=True,
                  initial_beam_cycles=provenance["initial_beam_cycles"],
                  initial_cache_and_transfer_queue_observed=True,
                  recorded_schedule_supplied_after_initialization=False,
                  expected_state_injected_after_initialization=False,
                  external_raw_controller_samples_supplied=True,
                  exact_sprite_headers=a.exact_sprites, cases=cases,
                  continued_after_divergence=a.continue_after_divergence,
                  comparison_boundary="Original DoGameFrame return, including omitted setvideo cost",
                  scope="Experimental predicted clock. Exact retained fields plus boundary Vcount are compared; "
                        "mean cadence and RNG horizons are separate diagnostics. No deployed or hardware claim.")
    (out / "prediction-check.json").write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result, indent=2))
    if a.expect_divergence:
        # This guard is for the bundled known-failing experiment, not an
        # alternative acceptance threshold for a new predictive implementation.
        assert not a.source, "Expected-divergence control is pinned to the bundled candidate"
        assert not strict and all(c["initialization_mismatches"] == 0 and
                                  c["first_state_diff_step"] == 2 for c in cases.values())
    elif not strict:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
