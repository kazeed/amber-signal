#include "nv_circuit.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <numbers>
#include <vector>

namespace {
using namespace amber_signal::dsp;
using namespace amber_signal::dsp::nv_detail;
struct Frame {
    Matrix matrix;
    Vector rhs;
};

double cpu() {
    timespec stamp{};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &stamp) != 0) {
        std::exit(EXIT_FAILURE);
    }
    return static_cast<double>(stamp.tv_sec) + 1e-9 * static_cast<double>(stamp.tv_nsec);
}
} // namespace

int main() {
    using Clock = std::chrono::steady_clock;
    std::vector<Frame> frames;
    Vector operating{};
    if (solve_bias(operating).status != NvStepStatus::converged) {
        return EXIT_FAILURE;
    }
    const auto bias = device_bias(operating);
    for (double rate : {44100, 48000, 88200, 96000}) {
        for (auto gain : {NvGain::open, NvGain::shunt_330_ohms, NvGain::shunt_120_ohms}) {
            for (auto method : {NvIntegration::backward_euler, NvIntegration::trapezoidal}) {
                NvSolverOptions options;
                options.integration = method;
                NvState state;
                state.accepted_gain = gain;
                for (std::size_t i = 0; i < static_cast<std::size_t>(rate * 0.4); ++i) {
                    const double time = static_cast<double>(i) / rate;
                    const double envelope = std::clamp(
                        std::min((time - 0.050) * 1000, (0.151 - time) * 1000), 0.0, 1.0);
                    const double input =
                        (0.0001 + envelope * 0.4999) * std::sin(2 * std::numbers::pi * 1000 * time);
                    const auto report = advance(state, bias, input, gain, rate, options);
                    if (i % 97 != 0 || report.status != NvStepStatus::converged) {
                        continue;
                    }
                    Vector absolute{};
                    for (std::size_t k = 0; k < 18; ++k) {
                        absolute[k] = operating[k] + state.voltage[k];
                    }
                    const auto eq = linearize(absolute, gain, input);
                    Frame frame{eq.conductance, {}};
                    const double alpha = (method == NvIntegration::trapezoidal ? 2 : 1) * rate;
                    for (std::size_t row = 0; row < 18; ++row) {
                        frame.rhs[row] = (static_cast<double>(row) - 9) * 1e-8;
                        for (std::size_t col = 0; col < 18; ++col) {
                            frame.matrix[row][col] += alpha * eq.capacitance[row][col];
                        }
                    }
                    frames.push_back(frame);
                }
            }
        }
    }
    double maximum_error{}, maximum_residual{}, checksum{};
    for (const auto& frame : frames) {
        Vector dense{}, sparse{};
        NvStepReport a, b;
        if (!solve_linear_system(frame.matrix, frame.rhs, dense, a, NvLinearSolve::dense) ||
            !solve_linear_system(frame.matrix, frame.rhs, sparse, b, NvLinearSolve::exact_zero) ||
            dense != sparse || a.min_scaled_pivot != b.min_scaled_pivot ||
            a.pivot_growth != b.pivot_growth ||
            a.linear_backward_error != b.linear_backward_error) {
            return EXIT_FAILURE;
        }
        maximum_error = std::max(maximum_error, a.linear_backward_error);
        for (std::size_t row = 0; row < 18; ++row) {
            double product{};
            for (std::size_t col = 0; col < 18; ++col) {
                product += frame.matrix[row][col] * dense[col];
            }
            maximum_residual = std::max(maximum_residual, std::abs(product - frame.rhs[row]));
        }
    }
    std::cout << std::setprecision(17)
              << "solver,repeat,matrices,cpu_ns_per_solve,wall_ns_per_solve,max_backward_error,"
                 "max_raw_residual,checksum\n";
    for (unsigned repeat = 0; repeat < 9; ++repeat) {
        for (unsigned order = 0; order < 2; ++order) {
            const bool candidate = (repeat + order) % 2 != 0;
            const auto method = candidate ? NvLinearSolve::exact_zero : NvLinearSolve::dense;
            const auto wall_start = Clock::now();
            const double start = cpu();
            for (unsigned batch = 0; batch < 8; ++batch) {
                for (const auto& frame : frames) {
                    Vector correction{};
                    NvStepReport report;
                    if (!solve_linear_system(frame.matrix, frame.rhs, correction, report, method)) {
                        return EXIT_FAILURE;
                    }
                    checksum += correction[0];
                }
            }
            const double elapsed = cpu() - start;
            const double wall = std::chrono::duration<double>(Clock::now() - wall_start).count();
            const double count = static_cast<double>(8 * frames.size());
            std::cout << (candidate ? "exact-zero" : "dense") << ',' << repeat << ','
                      << frames.size() << ',' << elapsed * 1e9 / count << ',' << wall * 1e9 / count
                      << ',' << maximum_error << ',' << maximum_residual << ',' << checksum << '\n';
        }
    }
}
