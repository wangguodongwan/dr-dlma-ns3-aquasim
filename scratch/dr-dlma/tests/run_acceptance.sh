#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
py=/home/ns3user/dqn-venv/bin/python
{
    echo "user=$(id -un) cwd=$PWD"
    echo "+ bash build_sim.sh"
    bash build_sim.sh
    echo "+ $py -Bu tests/test_phy_stack.py"
    "$py" -Bu tests/test_phy_stack.py
    echo "+ $py -Bu tests/test_dynamic.py"
    "$py" -Bu tests/test_dynamic.py
    echo "+ LeakSanitizer: tests/reset_lsan.cc"
    g++ -std=c++23 -fsanitize=leak -Wl,-rpath,"$PWD/build" -o build/reset_lsan \
        tests/reset_lsan.cc -Lbuild -ldr_dlma_sim
    LSAN_OPTIONS=exitcode=23 ./build/reset_lsan
    echo "PASS LeakSanitizer: no leaks reported"
} 2>&1 | tee build/acceptance.log
