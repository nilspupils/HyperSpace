#!/usr/bin/env bash
# Mandatory experiment matrix (TEST_PLAN.md §C), 48 kHz, all other controls matched.
# Usage: measurements/run_matrix.sh [path/to/hyperspace_render]
# Writes WAV (git-ignored) + JSON metrics into measurements/ir/ and a summary CSV.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
R="${1:-$HERE/../build/core/hyperspace_render}"
OUT="$HERE/ir"
mkdir -p "$OUT"
# Neutral base settings; per-run overrides replace a key instead of repeating an option.
declare -A BASE=([rate]=48000 [size]=50 [decay]=4 [damping]=0 [dispersion]=0 [diffusion]=0 [mix]=100
                 [predelay]=0 [output]=0 [width]=100 [wmotion]=0 [dimension]=2.5 [wsize]=50)

run() { # name, duration, excitation flags..., then key=value overrides
  local name="$1" dur="$2"; shift 2
  local -a exc=() args=()
  declare -A P=()
  for k in "${!BASE[@]}"; do P[$k]="${BASE[$k]}"; done
  for a in "$@"; do
    if [[ "$a" == *=* ]]; then P[${a%%=*}]="${a#*=}"; else exc+=("$a"); fi
  done
  for k in "${!P[@]}"; do args+=("--$k" "${P[$k]}"); done
  "$R" --duration "$dur" "${exc[@]}" "${args[@]}" --out "$OUT/$name.wav" --metrics "$OUT/$name.json" 2>"$OUT/$name.log" \
    || { echo "render failed: $name"; cat "$OUT/$name.log"; exit 1; }
  rm -f "$OUT/$name.log"
}

runp() { # preset renders: preset values only (no neutral base)
  local name="$1" dur="$2"; shift 2
  "$R" --rate 48000 --duration "$dur" "$@" --out "$OUT/$name.wav" --metrics "$OUT/$name.json" 2>/dev/null \
    || { echo "render failed: $name"; exit 1; }
}

# 1) dimension sweep, neutral (L-only, R-only and mono impulses, amplitude 0.25)
for d in 1 1.5 2 2.5 3 3.5 4; do
  for ch in left right mono; do run "dim_${d}_${ch}" 14 --impulse --channel "$ch" dimension="$d"; done
done
# 2) D=1..4 with dispersion 80 / damping 35, and with high input diffusion
for d in 1 2 3 4; do
  run "dim_${d}_disp80_damp35" 14 --impulse dimension="$d" dispersion=80 damping=35
  run "dim_${d}_diff95" 14 --impulse dimension="$d" diffusion=95
done
# 3) W motion on/off, W size low/default/high, minimum/maximum size at D=4
run d4_wmotion0   14 --impulse dimension=4
run d4_wmotion100 14 --impulse dimension=4 wmotion=100
for ws in 0 50 100; do run "d4_wsize${ws}" 14 --impulse dimension=4 wsize="$ws"; done
run d4_size0   14 --impulse dimension=4 size=0
run d4_size100 14 --impulse dimension=4 size=100
# 4) nominal RT60 validation (damping = dispersion = 0)
for dec in 1 4 10; do for d in 2 3 4; do run "rt60_${dec}s_d${d}" $((2*dec+4)) --impulse dimension="$d" decay="$dec"; done; done
# 5) factory presets: impulse, seeded noise burst, synthesized saw drone
for p in wire folded_spring silver_plate metal_chamber room cathedral event_horizon tesseract_drift; do
  runp "preset_${p}_impulse" 40 --impulse --preset "$p"
  runp "preset_${p}_burst"   20 --noise-burst --seed 1 --preset "$p"
  runp "preset_${p}_drone"   20 --drone --preset "$p"
done
python3 "$HERE/summarize.py" "$OUT" > "$HERE/summary.csv"
echo "wrote $HERE/summary.csv"
