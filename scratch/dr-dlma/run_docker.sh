#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
if [[ ! -e /.dockerenv ]] && command -v docker >/dev/null; then
    exec docker exec -u ns3user -w /workspace/dr-dlma-ns3/scratch/dr-dlma AquaSimdev bash run_docker.sh "$@"
fi
if [[ ! -f build/libdr_dlma_sim.so || sim/dr_dlma_sim.cc -nt build/libdr_dlma_sim.so ||
      sim/dr_dlma_sim.h -nt build/libdr_dlma_sim.so ]]; then
    bash build_sim.sh
fi
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 MPLBACKEND=Agg
exec /home/ns3user/dqn-venv/bin/python -Bu train.py "$@"
