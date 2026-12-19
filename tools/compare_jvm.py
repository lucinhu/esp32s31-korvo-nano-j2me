#!/usr/bin/env python3
"""Time the same eight Java kernels in separate nano_j2me and OpenJDK processes."""
import argparse
import json
import os
from pathlib import Path
import re
import statistics
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, required=True, help="Release test_jit_perf with NJ_ENABLE_JIT=1")
    parser.add_argument("--baseline", type=Path, help="An earlier build of the same test")
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--iterations", type=int, default=300000)
    parser.add_argument("--rounds", type=int, default=7)
    args = parser.parse_args()
    if args.rounds < 1 or args.iterations < 1:
        parser.error("rounds and iterations must be positive")
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    raw = {}
    sums = {}
    with tempfile.TemporaryDirectory() as temp:
        jar = str(Path(temp) / "jitperf.jar")
        subprocess.run(["bash", ROOT / "third_party/nano_j2me/tools/check_jit_perf.sh",
                        "--build-fixture-only", "--jar", jar], check=True)
        subprocess.run(["javac", "-cp", jar, "-d", temp, ROOT / "tests/JvmComparison.java"], check=True)
        java = ["-cp", temp + os.pathsep + jar, "JvmComparison", str(args.iterations)]
        nano = ["--jar", jar, "--iterations", str(args.iterations)]
        commands = {"nano": [args.binary.resolve(), *nano],
                    "java-int": ["java", "-Xint", *java], "java-default": ["java", *java],
                    "java-hot": ["java", "-Xbatch", *java, "warm"]}
        if args.baseline:
            commands["base"] = [args.baseline.resolve(), *nano]
        for run in range(args.rounds):
            order = list(commands)
            if run % 2:
                order.reverse()
            for name in order:
                log = subprocess.check_output(commands[name], text=True)
                (output / f"{name}-{run}.log").write_text(log)
                for line in log.splitlines():
                    if not line.startswith("RESULT "):
                        continue
                    r = dict(re.findall(r"(\w+)=(\S+)", line))
                    if r.get("mode") == "probe-only":
                        continue
                    label = name + ("-" + r["mode"] if "mode" in r else "")
                    kernel = r["kernel"]
                    checksum = int(r["checksum"], 16)
                    if sums.setdefault(kernel, checksum) != checksum:
                        raise RuntimeError(f"checksum mismatch in {label} {kernel}")
                    if r.get("mode") == "execute" and not int(r["native_blocks"]):
                        raise RuntimeError(f"no native execution in {label} {kernel}")
                    raw.setdefault(label, {}).setdefault(kernel, []).append(float(r["wall_ms"]))
    if len(raw) != (7 if args.baseline else 5) or len(sums) != 8:
        raise RuntimeError("incomplete JVM results")
    summary = {}
    for label, kernels in raw.items():
        if set(kernels) != set(sums) or any(len(v) != args.rounds for v in kernels.values()):
            raise RuntimeError(f"incomplete results in {label}")
        totals = [sum(r) for r in zip(*kernels.values())]
        summary[label] = {"total_median_ms": statistics.median(totals),
                          "kernel_median_ms": {k: statistics.median(v) for k, v in kernels.items()}}
        print(label, summary[label])
    version = subprocess.check_output(["java", "-version"], stderr=subprocess.STDOUT, text=True)
    (output / "comparison.json").write_text(json.dumps(dict(java=version, iterations=args.iterations,
        rounds=args.rounds, checksums=sums, summary=summary, timings_ms=raw), indent=2) + "\n")


if __name__ == "__main__":
    main()
