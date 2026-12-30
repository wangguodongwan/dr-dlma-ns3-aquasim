#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
root=$(cd ../.. && pwd)
version=$(tr -d '[:space:]' < "$root/VERSION")
mkdir -p build
libs=()
for name in aqua-sim-tg mobility internet energy network stats core; do
    libs+=("-lns${version}-${name}-optimized")
done
echo "Building libdr_dlma_sim.so against ns-$version (optimized)"
g++ -std=c++23 -O3 -DNDEBUG -DNS3_BUILD_PROFILE_OPTIMIZED -D__LINUX__ -fPIC -shared \
    -Wall -Wextra -Wno-unused-parameter -Wl,-z,defs -isystem "$root/build/include" \
    sim/dr_dlma_sim.cc -L"$root/build/lib" "${libs[@]}" \
    -Wl,-rpath,'$ORIGIN/../../../build/lib' -o build/libdr_dlma_sim.so
echo "Built $PWD/build/libdr_dlma_sim.so"
