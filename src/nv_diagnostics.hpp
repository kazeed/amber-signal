#ifndef AMBER_SIGNAL_NV_DIAGNOSTICS_HPP
#define AMBER_SIGNAL_NV_DIAGNOSTICS_HPP

// Only included by the explicitly instrumented offline build.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string_view>

namespace amber_signal::dsp::nv_detail::diagnostics {

constexpr std::array names{"advance",       "newton",       "evaluation",    "junctions",
                           "jacobian",      "linear",       "equilibration", "elimination",
                           "substitution",  "backtracking", "process",       "pivot_selection",
                           "factorization", "verification"};
enum Phase : std::size_t {
    advance,
    newton,
    evaluation,
    junctions,
    jacobian,
    linear,
    equilibration,
    elimination,
    substitution,
    backtracking,
    process,
    pivot_selection,
    factorization,
    verification
};

struct Recorder {
    std::array<long long, names.size()> ns{};
    std::array<std::size_t, names.size()> calls{};
    const bool profile = std::getenv("AMBER_NV_PROFILE") != nullptr;
    const std::size_t target = [] {
        const auto* value = std::getenv("AMBER_NV_TRACE_FRAME");
        return value == nullptr ? std::numeric_limits<std::size_t>::max()
                                : static_cast<std::size_t>(std::strtoull(value, nullptr, 10));
    }();
    std::size_t frame{};
    const bool retry = std::getenv("AMBER_NV_RETRY") != nullptr;
    bool trace{};

    const bool sparsity = std::getenv("AMBER_NV_STRUCTURE") != nullptr;
    std::array<std::array<unsigned, 18>, 18> pivot_counts{};
    std::array<std::array<unsigned, 18>, 18> pattern{};
    std::array<std::size_t, 3> samples{}, minimum{324, 324, 324}, maximum{}, near_zero{};

    ~Recorder() {
        if (sparsity) {
            for (std::size_t stage = 0; stage < 3; ++stage) {
                std::cerr << "structure," << stage << "," << samples[stage] << "," << minimum[stage]
                          << "," << maximum[stage] << "," << near_zero[stage] << "\n";
            }
            for (std::size_t row = 0; row < 18; ++row) {
                std::cerr << "pattern," << row;
                for (auto value : pattern[row]) {
                    std::cerr << "," << value;
                }
                std::cerr << "\npivots," << row;
                for (auto value : pivot_counts[row]) {
                    std::cerr << "," << value;
                }
                std::cerr << "\n";
            }
        }
        if (profile) {
            for (std::size_t i = 0; i < names.size(); ++i) {
                std::cerr << names[i] << ',' << calls[i] << ',' << ns[i] << '\n';
            }
        }
    }
};

inline thread_local Recorder recorder;

// Offline aggregate only: stages 0/raw, 1/equilibrated, 2/eliminated.
// The lower triangle retains eliminated entries in this implementation.
template <typename M> void structure(const M& matrix, bool eliminated, bool raw = false) {
    if (!recorder.sparsity) {
        return;
    }
    const std::size_t stage = raw ? 0 : (eliminated ? 2 : 1);
    std::size_t count{};
    for (std::size_t row = 0; row < 18; ++row) {
        for (std::size_t col = 0; col < 18; ++col) {
            const double value = matrix[row][col];
            count += value != 0;
            recorder.near_zero[stage] += value != 0 && std::abs(value) < 1e-12;
            if (!raw) {
                recorder.pattern[row][col] |= (value != 0 ? (eliminated ? 2U : 1U) : 0U);
            }
        }
    }
    ++recorder.samples[stage];
    recorder.minimum[stage] = std::min(recorder.minimum[stage], count);
    recorder.maximum[stage] = std::max(recorder.maximum[stage], count);
}

inline void pivot(std::size_t column, std::size_t row) {
    if (recorder.sparsity) {
        ++recorder.pivot_counts[column][row];
    }
}

class Timer {
  public:
    using Clock = std::chrono::steady_clock;

    explicit Timer(Phase phase) noexcept : phase_(phase) {
        if (recorder.profile) {
            start_ = Clock::now();
        }
    }

    ~Timer() {
        if (recorder.profile) {
            ++recorder.calls[phase_];
            recorder.ns[phase_] +=
                std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start_).count();
        }
    }

    Timer(const Timer&) = delete;
    Timer& operator=(const Timer&) = delete;

  private:
    Phase phase_;
    Clock::time_point start_{};
};

template <typename... Values> void record(std::string_view label, Values... values) {
    if (recorder.trace) {
        std::cerr << std::setprecision(17) << label;
        ((std::cerr << ',' << values), ...);
        std::cerr << '\n';
    }
}

template <typename Range> void vector(std::string_view label, const Range& values) {
    if (recorder.trace) {
        std::cerr << std::setprecision(17) << label;
        for (const auto value : values) {
            std::cerr << ',' << value;
        }
        std::cerr << '\n';
    }
}

} // namespace amber_signal::dsp::nv_detail::diagnostics

#define NV_DIAGNOSTIC(...) __VA_ARGS__
#endif
