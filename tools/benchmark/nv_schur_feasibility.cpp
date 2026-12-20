#include "nv_schur.hpp"

#include <chrono>
#include <cstdlib>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <numbers>
#include <string_view>
#include <vector>

#if defined(AMBER_NV_B3_KERNEL)
namespace amber_signal::dsp::nv_detail {
bool b3_linear_system(Matrix matrix, Vector rhs, Vector& result, NvStepReport& report) noexcept;
}
#endif

namespace {
using namespace amber_signal::dsp;
using namespace amber_signal::dsp::nv_detail;
using namespace amber_signal::dsp::nv_detail::schur_research;

struct Frame {
    NvLinearSystem system;
    std::size_t key;
};
struct Summary {
    std::size_t count{}, rejected{}, changed{};
    double correction{}, relative{}, backward{}, pivot{1}, growth{1}, cancellation{},
        condition_bound{};
};

double cpu() {
    timespec stamp{};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &stamp) != 0) {
        std::exit(EXIT_FAILURE);
    }
    return static_cast<double>(stamp.tv_sec) + 1e-9 * static_cast<double>(stamp.tv_nsec);
}
void require(bool ok, std::string_view message) {
    if (!ok) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

template <std::size_t N> double condition(Mat<N> matrix, bool scaled) {
    if (scaled) {
        Vec<N> columns{};
        for (auto& row : matrix) {
            double maximum{};
            for (double x : row) {
                maximum = std::max(maximum, std::abs(x));
            }
            for (std::size_t c = 0; c < N; ++c) {
                row[c] /= maximum;
                columns[c] = std::max(columns[c], std::abs(row[c]));
            }
        }
        for (auto& row : matrix) {
            for (std::size_t c = 0; c < N; ++c) {
                row[c] /= columns[c];
            }
        }
    }
    Lu<N> lu;
    if (!lu.prepare(matrix)) {
        return std::numeric_limits<double>::infinity();
    }
    double norm{};
    Vec<N> inverse_rows{};
    for (const auto& row : matrix) {
        double sum{};
        for (double x : row) {
            sum += std::abs(x);
        }
        norm = std::max(norm, sum);
    }
    for (std::size_t c = 0; c < N; ++c) {
        Vec<N> rhs{}, result{};
        rhs[c] = 1;
        require(lu.solve(rhs, result), "condition solve");
        for (std::size_t r = 0; r < N; ++r) {
            inverse_rows[r] += std::abs(result[r]);
        }
    }
    return norm * *std::max_element(inverse_rows.begin(), inverse_rows.end());
}

std::vector<Frame> corpus(bool quick) {
    std::vector<Frame> frames;
    Vector operating{};
    require(solve_bias(operating).status == NvStepStatus::converged, "bias");
    const auto bias = device_bias(operating);
    std::size_t rate_index{};
    for (double rate : {44100, 48000, 88200, 96000}) {
        for (auto gain : {NvGain::open, NvGain::shunt_330_ohms, NvGain::shunt_120_ohms}) {
            for (auto method : {NvIntegration::backward_euler, NvIntegration::trapezoidal}) {
                for (auto search : {NvSearch::weighted_max, NvSearch::absolute_energy,
                                    NvSearch::balanced_armijo}) {
                    for (unsigned signal = 0; signal < (quick ? 1U : 3U); ++signal) {
                        NvSolverOptions options;
                        options.integration = method;
                        options.search = search;
                        NvState state;
                        state.accepted_gain = gain;
                        std::size_t failures{};
                        const auto count =
                            quick ? 128U
                                  : static_cast<std::size_t>(rate * (signal == 0 ? 1.5 : 0.1));
                        for (std::size_t i = 0; i < count; ++i) {
                            const double time = static_cast<double>(i) / rate;
                            const double envelope = std::clamp(
                                std::min((time - 0.050) * 1000, (0.151 - time) * 1000), 0.0, 1.0);
                            double input = (0.0001 + envelope * 0.4999) *
                                           std::sin(2 * std::numbers::pi * 1000 * time);
                            if (signal == 1) {
                                input = 0.3 * std::sin(2 * std::numbers::pi * 7000 * time);
                            }
                            if (signal == 2) {
                                input = 0.5 * std::sin(2 * std::numbers::pi * 1000 * time);
                            }
                            const auto current_gain = time > 0.8 && time < 1 ? NvGain::open : gain;
                            const auto prior = state;
                            const bool trap = method == NvIntegration::trapezoidal &&
                                              !prior.restart && prior.accepted_gain == current_gain;
                            const auto key = rate_index * 6 +
                                             static_cast<std::size_t>(current_gain) * 2 +
                                             static_cast<std::size_t>(trap);
                            const auto report =
                                advance(state, bias, input, current_gain, rate, options);
                            failures += report.status != NvStepStatus::converged;
                            if (i % (quick ? 17U : 193U) == 0 ||
                                report.status != NvStepStatus::converged) {
                                frames.push_back({linear_system(prior, prior.voltage, bias, input,
                                                                current_gain, rate, options),
                                                  key});
                                if (report.status == NvStepStatus::converged) {
                                    frames.push_back(
                                        {linear_system(prior, state.voltage, bias, input,
                                                       current_gain, rate, options),
                                         key});
                                }
                            }
                        }
                        std::cerr << "trajectory," << rate << ',' << static_cast<int>(gain) << ','
                                  << static_cast<int>(method) << ',' << static_cast<int>(search)
                                  << ',' << signal << ',' << count << ',' << failures << '\n';
                    }
                }
            }
        }
        ++rate_index;
    }
    for (auto gain : {NvGain::open, NvGain::shunt_330_ohms, NvGain::shunt_120_ohms}) {
        const auto eq = linearize(operating, gain);
        frames.push_back({{eq.conductance, {}}, 24 + static_cast<std::size_t>(gain)});
        for (std::size_t row = 0; row < 18; ++row) {
            frames.back().system.rhs[row] = -eq.conduction[row];
        }
    }
    return frames;
}

template <std::size_t E>
void measure(const std::vector<Frame>& frames, std::array<std::size_t, E> passive,
             std::string_view name, bool quick) {
    std::vector<Reduction<E>> caches;
    for (std::size_t i = 0; i < 27; ++i) {
        caches.emplace_back(passive);
    }
    std::array<Matrix, 27> originals{};
    Summary summary;
    for (const auto& frame : frames) {
        const auto& system = frame.system;
        auto& cache = caches[frame.key];
        if (!cache.ready) {
            originals[frame.key] = system.jacobian;
            require(cache.prepare(system.jacobian), "passive factorization");
        }
        if (summary.count % 1024 == 0) {
            Mat<E> a{};
            Mat<18 - E> reduced{};
            for (std::size_t r = 0; r < E; ++r) {
                for (std::size_t c = 0; c < E; ++c) {
                    a[r][c] = system.jacobian[cache.passive[r]][cache.passive[c]];
                }
            }
            for (std::size_t r = 0; r < 18 - E; ++r) {
                for (std::size_t c = 0; c < 18 - E; ++c) {
                    reduced[r][c] =
                        system.jacobian[cache.active[r]][cache.active[c]] - cache.subtraction[r][c];
                }
            }
            std::cout << "conditioning," << name << ',' << frame.key << ',' << summary.count << ','
                      << condition(a, false) << ',' << condition(a, true) << ','
                      << condition(reduced, false) << ',' << condition(reduced, true) << ','
                      << condition(system.jacobian, false) << ','
                      << condition(system.jacobian, true) << '\n';
        }
        for (std::size_t r = 0; r < 18; ++r) {
            for (std::size_t c = 0; c < 18; ++c) {
                const bool rp = std::find(passive.begin(), passive.end(), r) != passive.end();
                const bool cp = std::find(passive.begin(), passive.end(), c) != passive.end();
                require(!(rp || cp) || system.jacobian[r][c] == originals[frame.key][r][c],
                        "invalid state-independent cache");
            }
        }
        Vector dense{}, zero{}, reduced{};
        NvStepReport a, b;
        require(solve_linear_system(system.jacobian, system.rhs, dense, a, NvLinearSolve::dense),
                "dense rejected corpus");
        require(
            solve_linear_system(system.jacobian, system.rhs, zero, b, NvLinearSolve::exact_zero) &&
                dense == zero,
            "B4 comparison");
#if defined(AMBER_NV_B3_KERNEL)
        Vector original{};
        NvStepReport original_report;
        require(b3_linear_system(system.jacobian, system.rhs, original, original_report) &&
                    original == dense && original_report.min_scaled_pivot == a.min_scaled_pivot &&
                    original_report.pivot_growth == a.pivot_growth &&
                    original_report.linear_backward_error == a.linear_backward_error,
                "B3 numerical regression");
#endif
        double pivot{1}, growth{1}, cancellation{};
        ++summary.count;
        Lu<18 - E> factors;
        if (!cache.solve(system.jacobian, system.rhs, reduced, pivot, growth, cancellation, true,
                         &factors)) {
            ++summary.rejected;
            continue;
        }
        double difference{}, magnitude{};
        for (std::size_t i = 0; i < 18; ++i) {
            difference = std::max(difference, std::abs(dense[i] - reduced[i]));
            magnitude = std::max(magnitude, std::abs(dense[i]));
        }
        summary.changed += difference != 0;
        summary.correction = std::max(summary.correction, difference);
        if (magnitude > 0) {
            summary.relative = std::max(summary.relative, difference / magnitude);
        }
        Vector rows{}, columns{};
        summary.backward = std::max(summary.backward, backward_error(system.jacobian, system.rhs,
                                                                     reduced, &rows, &columns));
        const double condition_bound =
            cache.condition_bound(system.jacobian, rows, columns, factors);
        require(std::isfinite(condition_bound), "nonfinite full condition bound");
        summary.condition_bound = std::max(summary.condition_bound, condition_bound);
        if (summary.count % 1024 == 1) {
            require(condition_bound >= condition(system.jacobian, true),
                    "condition bound below inverse-norm estimate");
        }
        summary.pivot = std::min(summary.pivot, pivot);
        summary.growth = std::max(summary.growth, growth);
        summary.cancellation = std::max(summary.cancellation, cancellation);
    }
    require(summary.rejected == 0 &&
                summary.backward <= 18 * std::numeric_limits<double>::epsilon() &&
                summary.condition_bound < 1 / (18 * std::numeric_limits<double>::epsilon()),
            "offline gate failed");
    std::cout << "summary," << name << ',' << summary.count << ',' << summary.rejected << ','
              << summary.changed << ',' << summary.correction << ',' << summary.relative << ','
              << summary.backward << ',' << summary.pivot << ',' << summary.growth << ','
              << summary.cancellation << ',' << summary.condition_bound << '\n';
    // Optimistic cached cost: no key comparison/preparation; full residual is timed
    // separately so its mandatory cost cannot disappear in an attractive kernel result.
    double checksum{};
#if defined(AMBER_NV_B3_KERNEL)
    constexpr unsigned variants = 5;
#else
    constexpr unsigned variants = 4;
#endif
    for (unsigned repeat = 0; repeat < (quick ? 1U : 9U); ++repeat) {
        for (unsigned order = 0; order < variants; ++order) {
            const unsigned variant = (repeat + order) % variants;
            const auto wall_start = std::chrono::steady_clock::now();
            const double start = cpu();
            for (const auto& frame : frames) {
                Vector result{};
#if defined(AMBER_NV_B3_KERNEL)
                if (variant == 4) {
                    NvStepReport report;
                    require(
                        b3_linear_system(frame.system.jacobian, frame.system.rhs, result, report),
                        "original B3 kernel");
                } else
#endif
                    if (variant < 2) {
                    NvStepReport report;
                    require(solve_linear_system(
                                frame.system.jacobian, frame.system.rhs, result, report,
                                variant == 0 ? NvLinearSolve::dense : NvLinearSolve::exact_zero),
                            "timed dense");
                } else {
                    double pivot{}, growth{}, cancellation{};
                    Lu<18 - E> factors;
                    require(caches[frame.key].solve(frame.system.jacobian, frame.system.rhs, result,
                                                    pivot, growth, cancellation, false, &factors),
                            "timed reduced");
                    if (variant == 3) {
                        Vector rows{}, columns{};
                        const double error = backward_error(frame.system.jacobian, frame.system.rhs,
                                                            result, &rows, &columns);
                        const double bound = caches[frame.key].condition_bound(
                            frame.system.jacobian, rows, columns, factors);
                        require(std::isfinite(error) &&
                                    error <= 18 * std::numeric_limits<double>::epsilon() &&
                                    std::isfinite(bound) &&
                                    bound < 1 / (18 * std::numeric_limits<double>::epsilon()),
                                "timed full guards");
                        checksum += error + bound * std::numeric_limits<double>::epsilon();
                    }
                }
                checksum += result[0];
            }
            const double elapsed = cpu() - start;
            const double wall =
                std::chrono::duration<double>(std::chrono::steady_clock::now() - wall_start)
                    .count();
            std::cout << "timing," << name << ',' << repeat << ',' << variant << ','
                      << frames.size() << ',' << elapsed * 1e9 / static_cast<double>(frames.size())
                      << ',' << wall * 1e9 / static_cast<double>(frames.size()) << ',' << checksum
                      << '\n';
        }
    }
}
} // namespace
int main(int argc, char** argv) {
    const bool quick = argc == 2 && std::string_view{argv[1]} == "--quick";
    require(argc == 1 || quick, "usage: nv_schur_feasibility [--quick]");
    std::cout << std::setprecision(17);
    std::cout << "metadata,workspace_bytes," << sizeof(SchurWorkspace) << ",cache_bytes,"
              << sizeof(schur_research::Passive9) << '\n';
    const auto frames = corpus(quick);
    measure(frames, std::array<std::size_t, 9>{u, p, s, t, b4, c4_b5, c5_b6, bias_node, nfilt},
            "passive9", quick);
    measure(frames, std::array<std::size_t, 4>{s, c5_b6, bias_node, nfilt}, "passive4", quick);
}
