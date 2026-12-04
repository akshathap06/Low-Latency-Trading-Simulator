#!/usr/bin/env python3
"""Collect benchmark JSON from a results directory into one summary.json
(consumed by the live demo page and the README charts).

usage: make_summary.py RESULTS_DIR OUT_JSON
"""
import json
import pathlib
import re
import sys

src = pathlib.Path(sys.argv[1])
out = pathlib.Path(sys.argv[2])
load = lambda name: json.loads((src / name).read_text())

machine = (src / "machine.txt").read_text() if (src / "machine.txt").exists() else ""
model = re.search(r"Model name:\s*(.+)", machine)
cpus = re.search(r"^CPU\(s\):\s*(\d+)", machine, re.M)

sweep = load("sweep.json")
summary = {
    "machine": f"{model.group(1).strip() if model else 'unknown CPU'}, {cpus.group(1) if cpus else '?'} vCPU (GitHub-hosted runner)",
    "ring": load("ring.json"),
    "pipeline_max": load("pipeline_max.json"),
    "pipeline_paced": load("pipeline_5m.json"),
    "pipeline_1m": load("pipeline_1m.json"),
    "sweep_configs": len(sweep["results"]),
    "sweep": sweep["results"],
}
out.write_text(json.dumps(summary, indent=2) + "\n")
print(f"wrote {out}")
