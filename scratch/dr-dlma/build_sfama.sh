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
g++ -std=c++23 -O3 -DNDEBUG -DNS3_BUILD_PROFILE_OPTIMIZED -D__LINUX__ \
    -Wall -Wextra -Wno-unused-parameter -isystem "$root/build/include" \
    sim/sfama.cc -L"$root/build/lib" "${libs[@]}" \
    -Wl,-rpath,'$ORIGIN/../../../build/lib' -o build/sfama
