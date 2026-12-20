#ifndef AMBER_SIGNAL_NV_CIRCUIT_HPP
#define AMBER_SIGNAL_NV_CIRCUIT_HPP

#include "amber_signal/dsp/nv_nonlinear.hpp"

namespace amber_signal::dsp::nv_detail {

using Vector = std::array<double, 18>;
using Matrix = std::array<Vector, 18>;
using Charges = std::array<double, 16>;

enum Node : std::size_t {
    u,
    p,
    s,
    t,
    b4,
    c4_b5,
    e4,
    c5_b6,
    e5,
    e6,
    bias_node,
    nfilt,
    tr4_c,
    tr4_b,
    tr5_c,
    tr5_b,
    tr6_c,
    tr6_b,
    ground,
    supply,
    generator,
};

struct ChargeSensitivity {
    // The production fixture uses 1 for every branch. Only offline tests may vary these.
    Charges multiplier{1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
};

struct NvEquations {
    Vector conduction{};
    Vector charge{};
    Matrix conductance{};
    Matrix capacitance{};
};

// Private offline linear-kernel comparison entry; uses the same Newton implementation.
[[nodiscard]] bool solve_linear_system(Matrix matrix, Vector rhs, Vector& solution,
                                       NvStepReport& report, NvLinearSolve method) noexcept;

[[nodiscard]] bool valid_options(const NvSolverOptions& options) noexcept;
[[nodiscard]] NvStepReport solve_bias(Vector& voltage) noexcept;
[[nodiscard]] double supply_current(const Vector& voltage) noexcept;
[[nodiscard]] NvEquations linearize(const Vector& voltage, NvGain gain, double drive = 0) noexcept;
[[nodiscard]] NvBias device_bias(const Vector& operating_point) noexcept;
struct SchurWorkspace;

[[nodiscard]] NvStepReport advance(NvState& state, const NvBias& bias, double drive, NvGain gain,
                                   double rate, const NvSolverOptions& options,
                                   const ChargeSensitivity& sensitivity = {}) noexcept;
[[nodiscard]] NvStepReport advance_with_workspace(NvState& state, const NvBias& bias, double drive,
                                                  NvGain gain, double rate,
                                                  const NvSolverOptions& options,
                                                  const ChargeSensitivity& sensitivity,
                                                  SchurWorkspace* workspace) noexcept;

// Read-only offline assembly of an original Newton system from explicit histories.
struct NvLinearSystem {
    Matrix jacobian;
    Vector rhs;
};
[[nodiscard]] NvLinearSystem linear_system(const NvState& prior, const Vector& trial,
                                           const NvBias& bias, double drive, NvGain gain,
                                           double rate, const NvSolverOptions& options) noexcept;

// Offline verification of the committed state against the original implicit step.
struct NvStepAudit {
    double scaled_kcl;
    double scaled_correction;
    bool history_matches;
};

[[nodiscard]] NvStepAudit audit_step(const NvState& prior, const NvState& accepted,
                                     const NvBias& bias, double drive, NvGain gain, double rate,
                                     const NvSolverOptions& options,
                                     const ChargeSensitivity& sensitivity = {}) noexcept;

} // namespace amber_signal::dsp::nv_detail

#endif
