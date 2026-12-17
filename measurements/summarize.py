#!/usr/bin/env python3
"""Collects hyperspace_render metrics JSON files into one CSV (stdlib only).
Units: energy = sum(x^2)/fs, times in seconds, frequencies in Hz, levels in dB."""
import csv
import glob
import json
import math
import os
import sys

d = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "ir")
w = csv.writer(sys.stdout)
w.writerow(["name", "excitation", "dimension", "size", "decay_target_s", "dispersion", "diffusion", "damping",
            "wsize", "wmotion", "energy_L", "energy_R", "LR_balance_db", "peak_L", "peak_R", "arrival_s",
            "edt_s", "t20_s", "t20_r2", "t20_ok", "t30_s", "t30_ok", "t20_250hz_s", "t20_1k_s", "t20_4k_s",
            "centroid_hz", "mixing_time_ned090_s", "ned_at_100ms", "ned_at_300ms", "late_corr", "late_side_mid_db",
            "last_above_-120dbfs_s", "build"])
for f in sorted(glob.glob(os.path.join(d, "*.json"))):
    j = json.load(open(f))
    m, p = j["metrics"], j["parameters"]
    ned = {round(t, 3): v for t, v in m["echo_density"]["profile"]}
    def ned_at(t):
        if not ned:
            return ""
        k = min(ned, key=lambda x: abs(x - t))
        return round(ned[k], 3)
    e = m["energy"]
    bal = 10 * math.log10(e[0] / e[1]) if e[0] > 0 and e[1] > 0 else ""
    bands = {int(b["center_hz"]): b["t20"] for b in m["bands"]}
    def fit(x):
        return round(x["rt60_s"], 4) if x["available"] else ""
    w.writerow([os.path.basename(f)[:-5], j["excitation"], p["dimension"], p["size"], p["decay"], p["dispersion"],
                p["diffusion"], p["damping"], p["wSize"], p["wMotion"], f"{e[0]:.4e}", f"{e[1]:.4e}",
                round(bal, 2) if bal != "" else "", round(m["peak"][0], 4), round(m["peak"][1], 4),
                round(m["arrival_time_s"], 5), fit(m["edt"]), fit(m["t20"]), round(m["t20"]["r2"], 5),
                m["t20"]["available"], fit(m["t30"]), m["t30"]["available"], fit(bands[250]), fit(bands[1000]),
                fit(bands[4000]), round(m["spectral_centroid_hz"], 1), m["echo_density"]["mixing_time_ned090_s"],
                ned_at(0.1), ned_at(0.3), round(m["late_interchannel_correlation"], 3),
                round(m["late_side_to_mid_db"], 2), m["last_above_minus120dbfs_s"], j["build"]])
