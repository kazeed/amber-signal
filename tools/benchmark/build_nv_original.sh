#!/usr/bin/env bash
# Build the original B3 circuit implementation with the B4 benchmark interface.
# Appended options retain the original layout prefix; the original ignores them.
set -euo pipefail
if [[ $# -lt 2 || $# -gt 3 ]]; then
    echo 'usage: build_nv_original.sh B4_RELEASE_BUILD OUTPUT_DIR [b3|b4]' >&2
    exit 2
fi
build=$(realpath "$1")
mkdir -p "$2"
out=$(realpath "$2")
case "${3:-b3}" in
 b3) revision=b924b7f1ce9236fa8c95e5790741736f87c9dcde792cc05a2f118e240f7e7d17 ;;
 b4) revision=62e47ea268c1dd74834cbe49b40d951149eaee07e5979dd37b7f55b6b465b331 ;;
 *) echo 'expected b3 or b4' >&2; exit 2 ;;
esac
git show "$revision:src/nv_nonlinear.cpp" > "$out/original-nonlinear.cpp"
g++-11 -std=c++20 -O3 -DNDEBUG -I src -I src/include -c "$out/original-nonlinear.cpp" -o "$out/original-nonlinear.o"
git show "$revision:src/nv_circuit.cpp" > "$out/original-circuit.cpp"
g++-11 -std=c++20 -O3 -DNDEBUG -I src -I src/include -c "$out/original-circuit.cpp" -o "$out/original-circuit.o"
ar rcs "$out/original.a" \
    "$build/CMakeFiles/amber_signal_dsp.dir/src/sample_rate.cpp.o" \
    "$build/CMakeFiles/amber_signal_dsp.dir/src/nv_linear.cpp.o" \
    "$out/original-nonlinear.o" \
    "$build/CMakeFiles/amber_signal_dsp.dir/src/nv_oversampling.cpp.o" \
    "$out/original-circuit.o"
g++-11 -O3 -DNDEBUG \
    "$build/CMakeFiles/amber_signal_nv_benchmark.dir/tools/benchmark/nv_benchmark.cpp.o" \
    "$out/original.a" -o "$out/original-benchmark"
