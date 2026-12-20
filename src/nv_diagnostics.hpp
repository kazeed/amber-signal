#ifndef AMBER_SIGNAL_NV_DIAGNOSTICS_HPP
#define AMBER_SIGNAL_NV_DIAGNOSTICS_HPP

// Only included by the explicitly instrumented offline build.
#include <array>
#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string_view>

namespace amber_signal::dsp::nv_detail::diagnostics {

constexpr std::array names{"advance",      "newton",       "evaluation",    "junctions",
                           "jacobian",     "linear",       "equilibration", "elimination",
                           "substitution", "backtracking", "process"};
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
    process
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
    bool energy_search{};

    ~Recorder() {
        if (profile) {
            for (std::size_t i = 0; i < names.size(); ++i) {
                std::cerr << names[i] << ',' << calls[i] << ',' << ns[i] << '\n';
            }
        }
    }
};

inline thread_local Recorder recorder;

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
