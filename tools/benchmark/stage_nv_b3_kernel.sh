#!/usr/bin/env bash
# Stage the actual B3 linear kernel in a separate translation unit with unique
# exported names, permitting same-corpus comparison without duplicate symbols.
set -euo pipefail
if [[ $# != 1 ]]; then
    echo 'usage: stage_nv_b3_kernel.sh OUTPUT_CPP' >&2
    exit 2
fi
{
    # Load standard headers before renaming exported project functions (in
    # particular, do not rename std::advance while parsing library headers).
    cat <<'CPP'
#include "nv_circuit.hpp"
#include "nv_processing_detail.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <utility>
CPP
    for name in valid_options solve_bias supply_current linearize device_bias advance audit_step; do
        echo "#define $name b3_kernel_$name"
    done
    git show b924b7f1ce9236fa8c95e5790741736f87c9dcde792cc05a2f118e240f7e7d17:src/nv_circuit.cpp
    cat <<'CPP'
namespace amber_signal::dsp::nv_detail {
bool b3_linear_system(Matrix matrix, Vector rhs, Vector& result, NvStepReport& report) noexcept {
    return solve_linear(matrix, rhs, result, report);
}
}
CPP
} > "$1"
