#include "../src/nv_circuit.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <numbers>
#include <string_view>

namespace {
using namespace amber_signal::dsp;
using namespace amber_signal::dsp::nv_detail;

void require(bool ok) {
    if (!ok) {
        std::cerr << "structured solver electrical/report parity failed\n";
        std::exit(EXIT_FAILURE);
    }
}

bool same_report(const NvStepReport& a, const NvStepReport& b) {
    return a.status == b.status && a.solves == b.solves && a.backtracks == b.backtracks &&
           a.scaled_residual == b.scaled_residual && a.max_residual_a == b.max_residual_a &&
           a.min_scaled_pivot == b.min_scaled_pivot && a.pivot_growth == b.pivot_growth &&
           a.linear_backward_error == b.linear_backward_error;
}

void linear_safety() {
    for (unsigned kind = 0; kind < 4; ++kind) {
        Matrix matrix{};
        Vector rhs{};
        for (std::size_t row = 0; row < 18; ++row) {
            // Row swaps, severe diagonal scales, dense fill, and rank loss.
            matrix[row][(row + 7) % 18] =
                kind == 1 ? std::pow(10.0, static_cast<double>(row) - 9) : 1;
            rhs[row] = static_cast<double>(row) * 1e-8;
            if (kind == 2) {
                for (std::size_t col = 0; col < 18; ++col) {
                    matrix[row][col] += 0.01 * std::sin(static_cast<double>(row * 18 + col));
                }
            }
        }
        if (kind == 3) {
            matrix[5] = matrix[4];
        }
        Vector a{}, b{};
        NvStepReport x, y;
        const bool ok = solve_linear_system(matrix, rhs, a, x, NvLinearSolve::dense);
        require(ok == solve_linear_system(matrix, rhs, b, y, NvLinearSolve::exact_zero));
        require(ok == (kind != 3));
        require(a == b && same_report(x, y));
    }
}

void trajectory(double rate, NvGain gain, NvSolverOptions options, bool extended) {
    Vector operating{};
    require(solve_bias(operating).status == NvStepStatus::converged);
    const auto bias = device_bias(operating);
    NvState dense{}, candidate{};
    dense.accepted_gain = candidate.accepted_gain = gain;
    auto alternative = options;
    alternative.linear_solve = NvLinearSolve::exact_zero;
    const auto frames = extended ? static_cast<std::size_t>(rate * 1.5) : 256U;
    std::size_t failed{};
    for (std::size_t i = 0; i < frames; ++i) {
        const double time = static_cast<double>(i) / rate;
        const double envelope =
            std::clamp(std::min((time - 0.050) * 1000, (0.151 - time) * 1000), 0.0, 1.0);
        double drive =
            extended ? (0.0001 + envelope * 0.4999) * std::sin(2 * std::numbers::pi * 1000 * time)
                     : 0.3 * std::sin(2 * std::numbers::pi * 7000 * time);
        if (!extended && i == 127) {
            drive = std::numeric_limits<double>::max();
        }
        auto current_gain = gain;
        if (extended ? (time > 0.8 && time < 1.0) : (i > 180)) {
            current_gain = NvGain::open;
        }
        const auto prior = dense;
        // Independent trajectories also prove identical prior histories at every step.
        const auto a = advance(dense, bias, drive, current_gain, rate, options);
        const auto b = advance(candidate, bias, drive, current_gain, rate, alternative);
        require(same_report(a, b));
        require(dense.voltage == candidate.voltage && dense.charge == candidate.charge &&
                dense.charge_current == candidate.charge_current &&
                dense.accepted_gain == candidate.accepted_gain &&
                dense.restart == candidate.restart);
        if (a.status == NvStepStatus::converged) {
            // Reassemble the original equations from the prior state with dense correction.
            const auto audit =
                audit_step(prior, candidate, bias, drive, current_gain, rate, options);
            require(audit.history_matches && audit.scaled_kcl <= 1 && audit.scaled_correction <= 1);
        } else {
            ++failed;
            require(candidate.voltage == prior.voltage && candidate.charge == prior.charge &&
                    candidate.charge_current == prior.charge_current && candidate.restart);
        }
    }
    std::cout << rate << ',' << static_cast<int>(gain) << ','
              << static_cast<int>(options.integration) << ',' << static_cast<int>(options.search)
              << ',' << options.current_relative << ',' << frames << ',' << failed << '\n';
}
} // namespace

int main(int argc, char** argv) {
    const bool extended = argc == 2 && std::string_view{argv[1]} == "--extended";
    require(argc == 1 || extended);
    linear_safety();
    NvSolverOptions invalid;
    invalid.linear_solve = static_cast<NvLinearSolve>(99);
    require(!valid_options(invalid));
    std::cout << "rate,gain,integration,search,current_relative,frames,failed\n";
    for (double rate : {44100, 48000, 88200, 96000}) {
        for (auto gain : {NvGain::open, NvGain::shunt_330_ohms, NvGain::shunt_120_ohms}) {
            for (auto method : {NvIntegration::backward_euler, NvIntegration::trapezoidal}) {
                for (auto search : {NvSearch::weighted_max, NvSearch::absolute_energy,
                                    NvSearch::balanced_armijo}) {
                    NvSolverOptions options;
                    options.integration = method;
                    options.search = search;
                    trajectory(rate, gain, options, extended);
                }
            }
        }
    }
    NvSolverOptions tight;
    tight.current_absolute *= 0.1;
    tight.current_relative *= 0.1;
    tight.voltage_absolute *= 0.1;
    tight.voltage_relative *= 0.1;
    trajectory(96000, NvGain::shunt_120_ohms, tight, extended);
}
