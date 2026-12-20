#include "../src/nv_schur.hpp"

#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <numbers>
#include <string_view>

namespace {
using namespace amber_signal::dsp;
using namespace amber_signal::dsp::nv_detail;
void require(bool ok, std::string_view message) {
    if (!ok) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

double difference(const auto& a, const auto& b) {
    double result{};
    for (std::size_t i = 0; i < a.size(); ++i) {
        result = std::max(result, std::abs(a[i] - b[i]));
    }
    return result;
}

void safety() {
    Matrix matrix{};
    Vector rhs{}, correction{};
    for (std::size_t i = 0; i < 18; ++i) {
        matrix[i][i] = 1;
        rhs[i] = static_cast<double>(i);
    }
    NvStepReport report;
    require(solve_linear_system(matrix, rhs, correction, report, NvLinearSolve::passive_schur) &&
                correction == rhs,
            "identity reconstruction");
    matrix[17][17] = 0;
    require(!solve_linear_system(matrix, rhs, correction, report, NvLinearSolve::passive_schur),
            "reduced rank loss");
    matrix[17][17] = 1;
    matrix[0][0] = 0;
    require(!solve_linear_system(matrix, rhs, correction, report, NvLinearSolve::passive_schur),
            "passive rank loss");
    matrix[0][0] = std::numeric_limits<double>::quiet_NaN();
    require(!solve_linear_system(matrix, rhs, correction, report, NvLinearSolve::passive_schur),
            "nonfinite rejection");
    matrix[0][0] = 1;
    SchurWorkspace workspace;
    ChargeSensitivity sensitivity;
    auto& cache = workspace.get(48000, sensitivity, NvGain::open, false);
    require(cache.prepare(matrix), "workspace prepare");
    require(workspace.get(48000, sensitivity, NvGain::open, false).ready, "same key reuse");
    require(!workspace.get(48000, sensitivity, NvGain::open, true).ready, "integration key");
    require(!workspace.get(48000, sensitivity, NvGain::shunt_120_ohms, false).ready, "gain key");
    require(!workspace.get(44100, sensitivity, NvGain::open, false).ready, "rate invalidation");
    require(workspace.get(44100, sensitivity, NvGain::open, false).prepare(matrix), "reprepare");
    sensitivity.multiplier[0] = 0.5;
    require(!workspace.get(44100, sensitivity, NvGain::open, false).ready,
            "sensitivity invalidation");
}

void trajectory(double rate, NvGain gain, NvSolverOptions options, unsigned signal, bool extended) {
    Vector operating{};
    require(solve_bias(operating).status == NvStepStatus::converged, "bias");
    const auto bias = device_bias(operating);
    NvState dense{}, zero{}, schur{};
    dense.accepted_gain = zero.accepted_gain = schur.accepted_gain = gain;
    auto alternate = options;
    alternate.linear_solve = NvLinearSolve::passive_schur;
    auto zero_options = options;
    zero_options.linear_solve = NvLinearSolve::exact_zero;
    SchurWorkspace workspace;
    const auto count = extended ? static_cast<std::size_t>(rate * (signal == 0 ? 1.5 : 0.1)) : 128U;
    std::size_t failed{}, dense_failed{}, status_differences{}, matched_status_differences{},
        effort_differences{};
    std::size_t first_divergence = count, first_failure = count, last_failure = count;
    double pre_v{}, pre_q{}, pre_i{}, matched_agreeing_v{};
    double voltage{}, charge{}, current{}, matched_voltage{}, max_kcl{}, max_correction{},
        backward{};
    Vector row_residual{};
    for (std::size_t i = 0; i < count; ++i) {
        const double time = static_cast<double>(i) / rate;
        const double env =
            std::clamp(std::min((time - 0.050) * 1000, (0.151 - time) * 1000), 0.0, 1.0);
        double input = (0.0001 + env * 0.4999) * std::sin(2 * std::numbers::pi * 1000 * time);
        if (signal == 1) {
            input = 0.3 * std::sin(2 * std::numbers::pi * 7000 * time);
        }
        if (signal == 2) {
            input = 0.5 * std::sin(2 * std::numbers::pi * 1000 * time);
        }
        if (!extended && i == 63) {
            input = std::numeric_limits<double>::max();
        }
        const auto g = (extended ? (time > 0.8 && time < 1) : i > 90) ? NvGain::open : gain;
        const auto prior = schur;
        auto matched = dense;
        const auto matched_prior = dense;
        const auto a = advance(dense, bias, input, g, rate, options);
        const auto z = advance(zero, bias, input, g, rate, zero_options);
        const auto b =
            advance_with_workspace(schur, bias, input, g, rate, alternate, {}, &workspace);
        // Independent same-prior replay separates local rounding from divergent histories.
        const auto m = advance(matched, bias, input, g, rate, alternate);
        require(a.status == z.status && dense.voltage == zero.voltage &&
                    dense.charge == zero.charge && dense.charge_current == zero.charge_current,
                "dense/exact-zero regression");
        for (const auto& entry :
             {std::pair{"dense", a}, std::pair{"schur", b}, std::pair{"matched", m}}) {
            if (entry.second.status != NvStepStatus::converged) {
                std::cerr << "failure," << rate << ',' << static_cast<int>(gain) << ','
                          << static_cast<int>(options.integration) << ','
                          << static_cast<int>(options.search) << ',' << signal << ','
                          << options.current_relative << ',' << entry.first << ',' << i << ','
                          << static_cast<int>(entry.second.status) << ',' << entry.second.solves
                          << ',' << entry.second.backtracks << '\n';
            }
        }
        if (a.status == m.status) {
            matched_agreeing_v =
                std::max(matched_agreeing_v, difference(dense.voltage, matched.voltage));
        }
        matched_status_differences += a.status != m.status;
        matched_voltage = std::max(matched_voltage, difference(dense.voltage, matched.voltage));
        if (a.status != b.status) {
            first_divergence = std::min(first_divergence, i);
            ++status_differences;
        }
        effort_differences += a.solves != b.solves || a.backtracks != b.backtracks;
        dense_failed += a.status != NvStepStatus::converged;
        if (b.status != NvStepStatus::converged) {
            ++failed;
            first_failure = std::min(first_failure, i);
            last_failure = i;
            require(schur.voltage == prior.voltage && schur.charge == prior.charge &&
                        schur.charge_current == prior.charge_current && schur.restart,
                    "rollback");
        } else {
            const auto audit = audit_step(prior, schur, bias, input, g, rate, options);
            require(audit.history_matches && audit.scaled_kcl <= 1 && audit.scaled_correction <= 1,
                    "original accepted-state audit");
            max_kcl = std::max(max_kcl, audit.scaled_kcl);
            max_correction = std::max(max_correction, audit.scaled_correction);
            const auto system = linear_system(prior, schur.voltage, bias, input, g, rate, options);
            for (std::size_t row = 0; row < 18; ++row) {
                row_residual[row] = std::max(row_residual[row], std::abs(system.rhs[row]));
            }
        }
        if (m.status == NvStepStatus::converged) {
            const auto audit = audit_step(matched_prior, matched, bias, input, g, rate, options);
            require(audit.history_matches && audit.scaled_kcl <= 1 && audit.scaled_correction <= 1,
                    "matched prior audit");
        }
        // Differences after first divergent status are explicitly marked in the CSV.
        voltage = std::max(voltage, difference(dense.voltage, schur.voltage));
        charge = std::max(charge, difference(dense.charge, schur.charge));
        current = std::max(current, difference(dense.charge_current, schur.charge_current));
        if (first_divergence == count) {
            pre_v = std::max(pre_v, difference(dense.voltage, schur.voltage));
            pre_q = std::max(pre_q, difference(dense.charge, schur.charge));
            pre_i = std::max(pre_i, difference(dense.charge_current, schur.charge_current));
        }
        backward = std::max(backward, b.linear_backward_error);
    }
    std::cout << rate << ',' << static_cast<int>(gain) << ','
              << static_cast<int>(options.integration) << ',' << static_cast<int>(options.search)
              << ',' << signal << ',' << options.current_relative << ',' << count << ','
              << dense_failed << ',' << failed << ',' << status_differences << ','
              << first_divergence << ',' << first_failure << ',' << last_failure << ','
              << matched_status_differences << ',' << effort_differences << ',' << voltage << ','
              << charge << ',' << current << ',' << matched_voltage << ',' << max_kcl << ','
              << max_correction << ',' << backward << ',' << pre_v << ',' << pre_q << ',' << pre_i
              << ',' << matched_agreeing_v;
    for (double residual : row_residual) {
        std::cout << ',' << residual;
    }
    std::cout << '\n';
}
} // namespace
int main(int argc, char** argv) {
    const bool extended = argc == 2 && std::string_view{argv[1]} == "--extended";
    require(argc == 1 || extended, "usage: nv_schur_tests [--extended]");
    safety();
    std::cout
        << std::setprecision(17)
        << "rate,gain,method,search,signal,tolerance,frames,dense_failed,schur_failed,status_"
           "differences,first_divergence,first_failure,last_failure,matched_status_differences,"
           "effort_differences,max_v,max_q,max_i,matched_max_v,max_kcl,max_correction,backward,pre_"
           "divergence_v,pre_divergence_q,pre_divergence_i,matched_agreeing_v";
    for (unsigned r = 0; r < 18; ++r) {
        std::cout << ",residual_" << r;
    }
    std::cout << '\n';
    for (double rate : {44100, 48000, 88200, 96000}) {
        for (auto gain : {NvGain::open, NvGain::shunt_330_ohms, NvGain::shunt_120_ohms}) {
            for (auto method : {NvIntegration::backward_euler, NvIntegration::trapezoidal}) {
                for (auto search : {NvSearch::weighted_max, NvSearch::absolute_energy,
                                    NvSearch::balanced_armijo}) {
                    for (unsigned signal = 0; signal < (extended ? 3U : 1U); ++signal) {
                        NvSolverOptions options;
                        options.integration = method;
                        options.search = search;
                        trajectory(rate, gain, options, signal, extended);
                    }
                }
            }
        }
    }
    NvSolverOptions tight;
    tight.current_absolute *= 0.1;
    tight.current_relative *= 0.1;
    tight.voltage_absolute *= 0.1;
    tight.voltage_relative *= 0.1;
    trajectory(96000, NvGain::shunt_120_ohms, tight, 0, extended);
}
