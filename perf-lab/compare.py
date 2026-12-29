#!/usr/bin/env python3
"""Run the variants of an example under perf stat and print them side by side.

    ./compare.py 06                 one example (number or full name)
    ./compare.py 03 06 14           several
    ./compare.py all                every example
    ./compare.py all --summary      one Markdown table row per example
    ./compare.py 06 --runs 5 --seconds 1
    ./compare.py 14 --events l1d.replacement,dtlb_load_misses.walk_active

Counts cover only the timed loop, not the setup. Each number comes from the
run with the median ns/op. Without a working perf you still get the times.
"""
import argparse
import math
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
BASE = ["cycles", "instructions", "branch-misses"]


def variants(source, binary):
    """[(column title, arguments)]. 01 to 07 name their pair in a // compare: line."""
    m = re.search(r"^// compare: (.+)$", source.read_text(), re.M)
    if m:
        return list(zip(("slow", "fast"), (v.split() for v in m.group(1).split("|"))))
    text = subprocess.run([binary], capture_output=True, text=True).stderr
    return [(v, [v]) for v in text.split("variants: check")[1].split()]


def events_for(source):
    m = re.search(r"^// perf: (.+)$", source.read_text(), re.M)
    return [e.strip() for e in m.group(1).split(",")] if m else []


def parse_counts(path):
    counts = {}
    for line in path.read_text().splitlines():
        f = line.split(",")
        if len(f) > 4 and not line.startswith("#"):
            # value, unit, event, time running, percent running, ...
            name = re.sub(r":[a-zA-Z]+$", "", f[2])
            try:
                counts[name] = float(f[0])
            except ValueError:
                counts[name] = None  # <not supported> or <not counted>
    return counts


def run_once(binary, variant, events, seconds, use_perf):
    cmd = [binary, *variant, "--seconds", str(seconds)]
    counts, err = {}, ""
    with tempfile.TemporaryDirectory() as d:
        env = dict(os.environ)
        if use_perf:
            ctl, ack, out = Path(d, "ctl"), Path(d, "ack"), Path(d, "out")
            os.mkfifo(ctl)
            os.mkfifo(ack)
            env.update(PERF_CTL_FIFO=str(ctl), PERF_ACK_FIFO=str(ack))
            cmd = ["perf", "stat", "-x,", "-o", str(out), "-D", "-1",
                   "--control", f"fifo:{ctl},{ack}", "-e", ",".join(events), "--"] + cmd
        p = subprocess.run(cmd, capture_output=True, text=True, env=env)
        if p.returncode != 0:
            return None, p.stderr
        if use_perf:
            counts = parse_counts(out)
    info = dict(line.split(None, 1) for line in p.stdout.splitlines() if len(line.split(None, 1)) == 2)
    if "variant" not in info:  # bench.hpp output: "ns/load 65.351" and "load 3.355e+07"
        info["op"] = next(k[3:] for k in info if k.startswith("ns/"))
        info["ns_per_op"], info["ops"] = info["ns/" + info["op"]], info[info["op"]]
    for k in ("ns_per_op", "ops", "kernel", "faults", "switches"):
        info[k] = float(info.get(k, "nan"))
    return {**info, "counts": counts}, err


def measure(binary, variant, events, args):
    runs = []
    for _ in range(args.runs):
        r, err = run_once(binary, variant, events, args.seconds, args.use_perf)
        if r is None and args.use_perf:
            print(f"perf failed, times only:\n{err}", file=sys.stderr)
            args.use_perf = False
            r, err = run_once(binary, variant, events, args.seconds, False)
        if r is None:
            sys.exit(err)
        runs.append(r)
    runs.sort(key=lambda r: r["ns_per_op"])
    return runs[len(runs) // 2]


def fmt(x):
    if x is None:
        return "n/a"
    if x == 0:
        return "0"
    if x >= 100:
        return f"{x:,.0f}"
    if x >= 10:
        return f"{x:.1f}"
    return f"{x:.2f}" if x >= 0.01 else f"{x:.4f}"


def table(name, names, res, events):
    op = res[0]["op"]
    rows = [(f"ns per {op}", [fmt(r["ns_per_op"]) for r in res]),
            ("speedup", ["1.0x"] + [f"{res[0]['ns_per_op'] / r['ns_per_op']:.1f}x" for r in res[1:]])]

    def per_op(event):
        vals = []
        for r in res:
            c = r["counts"].get(event)
            vals.append(fmt(None if c is None else c / r["ops"]))
        return vals

    if any(r["counts"] for r in res):
        for e in ["cycles", "instructions"]:
            rows.append((f"{e} per {op}", per_op(e)))
        ipc = []
        for r in res:
            c, i = r["counts"].get("cycles"), r["counts"].get("instructions")
            ipc.append(fmt(i / c if c and i is not None else None))
        rows.append(("IPC", ipc))
        for e in events:
            if e not in ("cycles", "instructions"):
                rows.append((f"{e} per {op}", per_op(e)))
    if not any(math.isnan(r["kernel"]) for r in res):
        rows.append(("time in the kernel", [f"{r['kernel']:.0f}%" for r in res]))
    for key, label in (("faults", "page faults"), ("switches", "voluntary context switches")):
        if any(r[key] / r["ops"] >= 0.001 for r in res):
            rows.append((f"{label} per {op}", [fmt(r[key] / r["ops"]) for r in res]))

    w = max(len(r[0]) for r in rows)
    print(f"\n{name}")
    print(f"  {'':{w}}" + "".join(f"{n:>12}" for n in names))
    for label, vals in rows:
        print(f"  {label:{w}}" + "".join(f"{v:>12}" for v in vals))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("examples", nargs="+")
    ap.add_argument("--runs", type=int, default=3)
    ap.add_argument("--seconds", type=float, default=0.5)
    ap.add_argument("--events", help="comma-separated events, instead of the example's own")
    ap.add_argument("--summary", action="store_true")
    args = ap.parse_args()
    args.use_perf = shutil.which("perf") is not None
    if not args.use_perf:
        print("perf is not installed, times only", file=sys.stderr)
    os.chdir(HERE)

    sources = sorted(HERE.glob("[0-9][0-9]_*/*.cpp"))
    if "all" not in args.examples:
        picked = []
        for want in args.examples:
            hit = [s for s in sources if want in (s.stem, s.parent.name) or s.parent.name[:2] == want.zfill(2)]
            if not hit:
                sys.exit(f"no example {want}")
            picked += hit
        sources = picked
    subprocess.run(["make", "-s"] + [f"bin/{s.stem}" for s in sources], check=True)

    for s in sources:
        binary = f"bin/{s.stem}"
        extra = args.events.split(",") if args.events else events_for(s)
        events = BASE + [e for e in extra if e not in BASE]
        if "// compare:" not in s.read_text() and "common/lab.hpp" not in s.read_text():
            print(f"\n{s.parent.name} has no slow and fast pair, see its README")
            continue
        pairs = variants(s, binary)
        names = [title for title, _ in pairs]
        res = [measure(binary, v, events, args) for _, v in pairs]
        title = s.parent.name
        if pairs[0][1] != ["slow"]:
            title += "   (" + " vs. ".join(" ".join(v) for _, v in pairs) + ")"
        if args.summary:
            t = " / ".join(fmt(r["ns_per_op"]) for r in res)
            x = " / ".join(f"{res[0]['ns_per_op'] / r['ns_per_op']:.1f}x" for r in res[1:])
            print(f"| {s.parent.name} | {res[0]['op']} | {t} | {x} |", flush=True)
        else:
            table(title, names, res, events)


if __name__ == "__main__":
    main()
