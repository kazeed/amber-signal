#include "nv_circuit.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace {

using namespace amber_signal::dsp;
using namespace amber_signal::dsp::nv_detail;

using Complex = std::complex<double>;
using ComplexVector = std::array<Complex, Vector{}.size()>;

void ac(const Vector& operating_point) {
    constexpr double pi = std::numbers::pi;
    std::cout << "gain,hz,pg_real,pg_imag,pu_real,pu_imag\n";
    for (auto gain : {NvGain::open, NvGain::shunt_330_ohms, NvGain::shunt_120_ohms}) {
        const auto assembled = linearize(operating_point, gain);
        for (const double hz : {20.0, 100.0, 1000.0, 10000.0, 20000.0}) {
            std::array<ComplexVector, Vector{}.size()> matrix{};
            ComplexVector rhs{};
            rhs[u] = 1e-3;
            for (std::size_t row = 0; row < rhs.size(); ++row) {
                for (std::size_t col = 0; col < rhs.size(); ++col) {
                    matrix[row][col] = {assembled.conductance[row][col],
                                        2 * pi * hz * assembled.capacitance[row][col]};
                }
            }
            for (std::size_t k = 0; k < rhs.size(); ++k) {
                std::size_t pivot = k;
                for (std::size_t row = k + 1; row < rhs.size(); ++row) {
                    if (std::abs(matrix[row][k]) > std::abs(matrix[pivot][k])) {
                        pivot = row;
                    }
                }
                std::swap(matrix[k], matrix[pivot]);
                std::swap(rhs[k], rhs[pivot]);
                for (std::size_t row = k + 1; row < rhs.size(); ++row) {
                    const auto factor = matrix[row][k] / matrix[k][k];
                    for (std::size_t col = k + 1; col < rhs.size(); ++col) {
                        matrix[row][col] -= factor * matrix[k][col];
                    }
                    rhs[row] -= factor * rhs[k];
                }
            }
            for (std::size_t row = rhs.size(); row-- > 0;) {
                for (std::size_t col = row + 1; col < rhs.size(); ++col) {
                    rhs[row] -= matrix[row][col] * rhs[col];
                }
                rhs[row] /= matrix[row][row];
            }
            const auto pu = rhs[p] / rhs[u];
            std::cout << static_cast<int>(gain) << ',' << hz << ',' << rhs[p].real() << ','
                      << rhs[p].imag() << ',' << pu.real() << ',' << pu.imag() << '\n';
        }
    }
}

double burst_envelope(double time, double peak) {
    const double fraction =
        std::clamp(std::min((time - 0.050) * 1000, (0.151 - time) * 1000), 0.0, 1.0);
    return 0.0001 + fraction * (peak - 0.0001);
}

void transient(const Vector& operating_point, std::string_view kind, double rate, NvGain gain,
               double amplitude, const NvSolverOptions& options, std::string_view variant,
               bool state_trace) {
    double duration = 0.05;
    double frequency = 1000;
    ChargeSensitivity sensitivity;
    if (kind == "burst") {
        duration = variant == "long" ? 1.5 : 0.4;
    } else if (kind == "automation") {
        duration = 0.1;
    } else if (kind == "parity") {
        duration = 0.25;
    } else if (kind == "alias") {
        frequency = 7000;
    }
    if (variant == "C13") {
        sensitivity.multiplier[5] = 1.1;
    } else if (variant == "C17") {
        sensitivity.multiplier[9] = 1.1;
    } else if (variant == "qbc5") {
        sensitivity.multiplier[13] = 1.1;
    } else if (variant == "junction") {
        std::fill(sensitivity.multiplier.begin() + 10, sensitivity.multiplier.end(), 1.1);
    }
    const auto count = static_cast<std::size_t>(std::llround(duration * rate));
    const auto bias = device_bias(operating_point);
    NvState state;
    state.accepted_gain = gain;
    std::cout << "t,g,u,p,status,solves,backtracks,kcl,scaled,pivot,growth,linear_error";
    if (kind == "burst") {
        std::cout << ",vbe4,vbc4,vbe5,vbc5,vbe6,vbc6,max_node_delta";
        for (int id = 8; id <= 17; ++id) {
            std::cout << ",qC" << id;
        }
        std::cout << ",qbe4,qbc4,qbe5,qbc5,qbe6,qbc6";
    }
    if (state_trace) {
        std::cout
            << ",gain,accepted_gain,restart,scaled_kcl_audit,scaled_correction_audit,history_ok";
        for (std::size_t i = 0; i < Vector{}.size(); ++i) {
            std::cout << ",x" << i;
        }
        for (std::size_t i = 0; i < Charges{}.size(); ++i) {
            std::cout << ",charge" << i << ",current" << i;
        }
    }
    std::cout << '\n';
    std::size_t gain_event{};
    const auto interval = static_cast<std::size_t>(rate * 0.003);
    for (std::size_t i = 0; i < count; ++i) {
        const double time = static_cast<double>(i) / rate;
        double input = amplitude * std::sin(2 * std::numbers::pi * frequency * time);
        if (kind == "burst") {
            input =
                burst_envelope(time, amplitude) * std::sin(2 * std::numbers::pi * frequency * time);
        } else if (kind == "edge") {
            input = time < 0.002 ? 0 : (time < 0.005 ? amplitude : (time < 0.008 ? -amplitude : 0));
        }
        if (kind == "automation" && i >= 17 && (i - 17) % interval == 0) {
            gain = static_cast<NvGain>(gain_event++ % 3);
        }
        const auto prior = state_trace ? state : NvState{};
        const auto report = advance(state, bias, input, gain, rate, options, sensitivity);
        std::cout << time << ',' << input << ',' << state.voltage[u] << ',' << state.voltage[p]
                  << ',' << static_cast<int>(report.status) << ',' << report.solves << ','
                  << report.backtracks << ',' << report.max_residual_a << ','
                  << report.scaled_residual << ',' << report.min_scaled_pivot << ','
                  << report.pivot_growth << ',' << report.linear_backward_error;
        if (kind == "burst") {
            const auto voltage = [&state, &operating_point](Node n) {
                return operating_point[n] + state.voltage[n];
            };
            std::cout << ',' << voltage(tr4_b) - voltage(e4) << ','
                      << voltage(tr4_b) - voltage(tr4_c) << ',' << voltage(tr5_b) - voltage(e5)
                      << ',' << voltage(tr5_b) - voltage(tr5_c) << ','
                      << voltage(tr6_b) - voltage(e6) << ',' << voltage(tr6_b) - voltage(tr6_c);
            double max_node_delta{};
            for (const double delta : state.voltage) {
                max_node_delta = std::max(max_node_delta, std::abs(delta));
            }
            std::cout << ',' << max_node_delta;
            for (const double stored : state.charge) {
                std::cout << ',' << stored;
            }
        }
        if (state_trace) {
            NvStepAudit audit{};
            if (report.status == NvStepStatus::converged) {
                audit = audit_step(prior, state, bias, input, gain, rate, options, sensitivity);
            } else {
                audit.history_matches = state.voltage == prior.voltage &&
                                        state.charge == prior.charge &&
                                        state.charge_current == prior.charge_current &&
                                        state.accepted_gain == prior.accepted_gain && state.restart;
            }
            std::cout << ',' << static_cast<int>(gain) << ','
                      << static_cast<int>(state.accepted_gain) << ',' << state.restart << ','
                      << audit.scaled_kcl << ',' << audit.scaled_correction << ','
                      << audit.history_matches;
            for (double voltage : state.voltage) {
                std::cout << ',' << voltage;
            }
            for (std::size_t branch = 0; branch < state.charge.size(); ++branch) {
                std::cout << ',' << state.charge[branch] << ',' << state.charge_current[branch];
            }
        }
        std::cout << '\n';
    }
}

} // namespace

int main(int argc, char** argv) {
    std::cout << std::setprecision(17);
    Vector operating_point{};
    if (solve_bias(operating_point).status != NvStepStatus::converged) {
        return EXIT_FAILURE;
    }
    if (argc == 2 && std::string_view{argv[1]} == "ac") {
        ac(operating_point);
        return EXIT_SUCCESS;
    }
    if (argc != 9 && argc != 10) {
        std::cerr << "usage: nv_solver_probe ac | KIND RATE GAIN(0..2) (be|trap) PEAK TOL_SCALE "
                     "BACKTRACKS VARIANT [weighted|energy|balanced]\n";
        return EXIT_FAILURE;
    }
    try {
        const std::string_view kind{argv[1]};
        const double rate = std::stod(argv[2]);
        const int gain = std::stoi(argv[3]);
        const std::string_view method{argv[4]};
        const double peak = std::stod(argv[5]);
        const double tolerance = std::stod(argv[6]);
        const int backtracks = std::stoi(argv[7]);
        const std::string_view variant{argv[8]};
        if (!(rate >= 44100 && rate <= 768000) || gain < 0 || gain > 2 || !std::isfinite(peak) ||
            !(tolerance > 0 && tolerance <= 100) || backtracks < 0 || backtracks > 12 ||
            (method != "be" && method != "trap") ||
            (kind != "burst" && kind != "parity" && kind != "tone" && kind != "edge" &&
             kind != "alias" && kind != "automation") ||
            (variant != "intact" && variant != "long" && variant != "C13" && variant != "C17" &&
             variant != "qbc5" && variant != "junction")) {
            return EXIT_FAILURE;
        }
        NvSolverOptions options;
        options.integration =
            method == "be" ? NvIntegration::backward_euler : NvIntegration::trapezoidal;
        options.current_absolute *= tolerance;
        options.current_relative *= tolerance;
        options.voltage_absolute *= tolerance;
        options.voltage_relative *= tolerance;
        options.max_backtracks = static_cast<unsigned>(backtracks);
        if (argc == 10) {
            const std::string_view search{argv[9]};
            if (search == "energy") {
                options.search = NvSearch::absolute_energy;
            } else if (search == "balanced") {
                options.search = NvSearch::balanced_armijo;
            } else if (search != "weighted") {
                return EXIT_FAILURE;
            }
        }
        transient(operating_point, kind, rate, static_cast<NvGain>(gain), peak, options, variant,
                  argc == 10);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
