#!/usr/bin/env python3
# -*- coding: utf-8 -*-
'''
Plot speedup vs. ncount, relative to a single CPU core, from mctest/mxtest results:
in TRACE time (solid lines) and in wall-clock time of the whole run (dashed lines).

  mcspeedup --instr PSI_DMC,templateSANS -n 1e5,1e6,1e7                  # CPU reference
  mcspeedup --instr PSI_DMC,templateSANS -n 1e6,1e7,1e8,1e9 --openacc    # on a GPU machine
  mcspeedup                                                              # only (re)plot

Every run is added to --testdir, and everything found there is plotted: to compare machines,
copy their result folders into one --testdir. Unknown options (--openacc, --mpi, --runmax,
--config, ...) are passed on to mctest.
'''
import argparse
import glob
import json
import os
import re
import subprocess
import sys
from collections import defaultdict

import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.lines import Line2D

COLORS = ["#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac", "#008a17", "#6a4ce2", "#ec4647"]  # first: reference


def simvalue(folder, test, key):
    ''' number after "key:" in the mccode.sim of a test, or NaN (e.g. NeXus output) '''
    sim = os.path.join(folder, test["instrname"], str(test["testnb"]), "mccode.sim")
    if not os.path.isfile(sim):
        return np.nan
    with open(sim, encoding="utf-8", errors="replace") as fp:
        m = re.search(r"^  %s: ([0-9.]+)" % key, fp.read(), re.M)
    return float(m[1]) if m else np.nan


def load(testdir):
    ''' {test: {label: {ncount: (wall-clock time, TRACE time)}}} and the labels that are single-core CPU runs '''
    data, cores = defaultdict(lambda: defaultdict(dict)), set()
    for f in sorted(glob.glob(os.path.join(testdir, "*", "testresults_*.json"))):
        with open(f, encoding="utf-8") as fp:
            res = json.load(fp)
        meta = res.pop("_meta")
        mode = re.search("_(openacc|openmp)", os.path.basename(f))
        label = (meta["gpu_type"] if mode and mode[1] == "openacc" else meta["cpu_type"]).strip()
        if mode and mode[1] == "openmp":
            label += " OpenMP"
        if "_openacc_funnel" in os.path.basename(f):
            label += " FUNNEL"
        if meta["mpi"]:
            nodes = [n for n in (simvalue(os.path.dirname(f), t, "Nodes") for t in res.values()) if n > 0]
            label += " MPI x %s" % ("%d" % nodes[0] if nodes else meta["mpi"])
        if not mode and not meta["mpi"]:
            label += " (1 core)"
        for name, t in res.items():
            if t["didrun"] and t["runtime"] and not t["scan"]:
                n = float(t["ncount"] or meta["ncount"]) * (t["statfactor"] or 1)
                runs = data[name][label]
                times = (t["runtime"], simvalue(os.path.dirname(f), t, "Trace") or np.nan)
                runs[n] = np.fmin(times, runs.get(n, np.nan))  # repeated runs: fastest
                if label.endswith("(1 core)"):
                    cores.add(label)
    return data, cores


def ref_time(x, y, n):
    ''' reference run time at n: interpolated, or beyond the largest ncount extrapolated
    linearly from the last two points. NaN below the smallest ncount. '''
    x, y = x[~np.isnan(y)], y[~np.isnan(y)]
    if not len(x):
        return np.full(len(n), np.nan)
    slope = (y[-1] - y[-2]) / (x[-1] - x[-2]) if len(x) > 1 else y[-1] / x[-1]
    return np.where(n > x[-1], y[-1] + slope * (n - x[-1]), np.interp(n, x, y, left=np.nan))


def plot(data, ref, output):
    # same color for a device in all plots
    labels = [ref] + sorted({l for d in data.values() for l in d} - {ref})
    if len(labels) > len(COLORS):
        print("ERROR: more than %d devices to plot, use separate --testdir folders" % len(COLORS))
        exit(-1)
    tests = sorted(t for t in data if ref in data[t])
    for t in sorted(set(data) - set(tests)):
        print("Skipping %s: not run on the reference %s" % (t, ref))
    cols = min(3, len(tests))
    rows = -(-len(tests) // cols)
    fig, axes = plt.subplots(rows, cols, figsize=(6 * cols, 5 * rows), squeeze=False, layout="constrained")
    for ax in axes.flat[len(tests):]:
        ax.remove()
    for ax, test in zip(axes.flat, tests):
        xref = np.array(sorted(data[test][ref]))
        yref = np.array([data[test][ref][v] for v in xref])
        for label, color in zip(labels, COLORS):
            n = np.array(sorted(data[test].get(label, {})))
            if not len(n):
                continue
            times = np.array([data[test][label][v] for v in n])
            for i, what, style in ((1, "TRACE", "-"), (0, "wall-clock", "--")):
                speedup = ref_time(xref, yref[:, i], n) / times[:, i]
                if np.isnan(speedup).all():
                    continue
                text = None if label == ref else "%s: max. %.3g" % (what, np.nanmax(speedup))
                ax.plot(n, speedup, style, marker="o", color=color, lw=2, ms=6, label=text)
                ax.plot(n[n > xref[-1]], speedup[n > xref[-1]], "o", color=color, mfc="white", ms=6)
                if label == ref:
                    break  # both are 1
        ax.set(xscale="log", yscale="log", title="Problem: " + test, xlabel="Problem size (ncount)", ylabel="Relative speedup")
        ax.set_ylim(min(ax.get_ylim()[0], 0.1), max(ax.get_ylim()[1], 10))
        ax.grid(color="0.9")
        ax.set_axisbelow(True)
        if ax.get_legend_handles_labels()[0]:
            ax.legend(fontsize="small")
    handles = [Line2D([], [], color=color, lw=2, marker="o", label=label) for label, color in zip(labels, COLORS)]
    handles += [Line2D([], [], color="0.4", lw=2, ls="-", label="TRACE time"),
                Line2D([], [], color="0.4", lw=2, ls="--", label="Wall-clock time"),
                Line2D([], [], color="0.4", lw=0, marker="o", mfc="white", label="1-core time extrapolated")]
    fig.legend(handles=handles, loc="lower center", bbox_to_anchor=(0.5, 1), ncol=cols)
    fig.savefig(output, dpi=150, bbox_inches="tight")  # tight: include the legend above the panels
    print("Wrote " + output)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter, allow_abbrev=False)
    parser.add_argument("--instr", help="instrument(s) to run, comma-separated regexes as in mctest")
    parser.add_argument("-n", "--ncount", default="1e5,1e6,1e7", help="comma-separated ncounts (default: %(default)s)")
    parser.add_argument("--testdir", default="speedup", help="folder with mctest results (default: %(default)s)")
    parser.add_argument("--ref", default="", help="reference CPU, part of its name (needed if --testdir has several)")
    parser.add_argument("-o", "--output", default="speedup.pdf", help="plot file, .pdf/.png/.svg (default: %(default)s)")
    args, extra = parser.parse_known_args()

    if args.instr:
        os.makedirs(args.testdir, exist_ok=True)
        if not any(a.startswith("--mpi") for a in extra):
            extra.append("--no-mpi")
        if not any(a.startswith("--runmax") for a in extra):
            extra.append("--runmax=1000000")  # s: no 1 h limit, large ncounts take longer
        # mctest.py for mcspeedup.py, mxtest.py for mxspeedup.py
        mctest = os.path.join(os.path.dirname(os.path.abspath(__file__)), os.path.basename(__file__).replace("speedup", "test"))
        for n in args.ncount.split(","):
            ret = subprocess.run([sys.executable, "-u", mctest, "--instr", args.instr,
                                  "-n%g" % float(n), "--force-ncount",
                                  "--testdir", args.testdir, "--suffix", "speedup", "--noscans", "--noplots",
                                  "--skipnontest", "--permissive"] + extra).returncode
            if ret:
                print("ERROR: %s failed" % mctest)
                exit(-1)
    elif extra:
        parser.error("--instr is needed to run mctest with " + " ".join(extra))

    data, cores = load(args.testdir)
    refs = sorted(c for c in cores if args.ref.lower() in c.lower())
    if len(refs) != 1:
        print("ERROR: need one single-core CPU reference in %s, select with --ref. Found: %s" % (args.testdir, refs or "none"))
        exit(-1)
    plot(data, refs[0], args.output)


if __name__ == "__main__":
    main()
