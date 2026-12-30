#!/usr/bin/env bash
# Build missing drivers, preserve matching checkpoints and reproduce all figures.
set -euo pipefail
cd "$(dirname "$0")"
PY=/home/ns3user/dqn-venv/bin/python
jobs=${JOBS:-12}
if [[ ! -s build/libdr_dlma_sim.so || sim/dr_dlma_sim.cc -nt build/libdr_dlma_sim.so ||
      sim/dr_dlma_sim.h -nt build/libdr_dlma_sim.so ]]; then
    bash tests/run_acceptance.sh
fi
if [[ ! -x build/sfama || sim/sfama.cc -nt build/sfama || build_sfama.sh -nt build/sfama ]]; then
    bash build_sfama.sh
fi
"$PY" -Bu experiments/run_fig5_fig8.py --jobs "$jobs" "$@"
"$PY" -Bu experiments/check_fig8.py --jobs 3 "$@"
"$PY" -Bu tests/test_sweep.py "$@"
"$PY" -Bu tests/check_sfama.py
"$PY" -Bu tests/test_agents.py
"$PY" -Bu experiments/run_final.py --no-trace --jobs "$jobs" "$@"
"$PY" -Bu experiments/report_final.py "$@"
