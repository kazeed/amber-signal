#ifndef AMBER_SIGNAL_DSP_NV_NONLINEAR_HPP
#define AMBER_SIGNAL_DSP_NV_NONLINEAR_HPP

#include "amber_signal/dsp/nv_processing.hpp"

#include <array>
#include <optional>
#include <span>

namespace amber_signal::dsp {

enum class NvIntegration { backward_euler, trapezoidal };

// The energy policies are opt-in research comparisons. All policies use the
// same implicit equations and final KCL and voltage-correction tests.
enum class NvSearch { weighted_max, absolute_energy, balanced_armijo };

// Research alternative: skip only exactly zero elimination multipliers.
enum class NvLinearSolve { dense, exact_zero, passive_schur };

struct NvSolverOptions {
    NvIntegration integration{NvIntegration::trapezoidal};
    unsigned max_iterations{24};
    unsigned max_backtracks{10};
    double current_absolute{2e-14};
    double current_relative{1e-8};
    double voltage_absolute{2e-12};
    double voltage_relative{1e-8};
    NvSearch search{NvSearch::weighted_max};
    NvLinearSolve linear_solve{NvLinearSolve::dense};
};

enum class NvStepStatus { converged, model_domain, singular, no_descent, iteration_limit };

struct NvStepReport {
    NvStepStatus status{NvStepStatus::converged};
    unsigned solves{};
    unsigned backtracks{};
    double scaled_residual{};
    double max_residual_a{};
    double min_scaled_pivot{1.0};
    double pivot_growth{1.0};
    double linear_backward_error{};
};

namespace nv_detail {

struct NvDeviceBias {
    double be{};
    double bc{};
    double collector{};
    double base{};
    double qbe{};
    double qbc{};
};

using NvBias = std::array<NvDeviceBias, 3>;

// Fixed workspaces, stored inline. Charge history is one entry per physical
// charge branch, in C and A respectively, rather than one per nodal row.
struct NvState {
    std::array<double, 18> voltage{};
    std::array<double, 16> charge{};
    std::array<double, 16> charge_current{};
    NvGain accepted_gain{NvGain::open};
    NvStepReport report{};
    bool restart{};
};

} // namespace nv_detail

// Isolated NV research fixture with the AS-09 substitute transistor. The
// on-stream ownership, voltages, buffer rules and events match NvLinearProcessor.
class NvNonlinearProcessor {
  public:
    using InputChannel = std::span<const double>;
    using OutputChannel = std::span<double>;

    [[nodiscard]] NvStatus prepare(double sample_rate, ChannelLayout layout, NvGain gain,
                                   const NvSolverOptions& options = {}) noexcept;
    void reset() noexcept;

    [[nodiscard]] NvProcessResult process(std::span<const InputChannel> input,
                                          std::span<const OutputChannel> output,
                                          std::span<const NvGainEvent> events = {}) noexcept;

    [[nodiscard]] std::optional<double> input_terminal_voltage(std::size_t channel) const noexcept;
    [[nodiscard]] std::optional<NvStepReport> last_step(std::size_t channel) const noexcept;

  private:
    nv_detail::NvBias bias_{};
    std::array<nv_detail::NvState, 2> state_{};
    NvSolverOptions options_{};
    double rate_{};
    std::size_t channels_{};
    NvGain initial_gain_{NvGain::open};
    NvGain gain_{NvGain::open};
};

} // namespace amber_signal::dsp

#endif
