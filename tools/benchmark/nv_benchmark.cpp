#include "amber_signal/dsp/nv_nonlinear.hpp"
#include "amber_signal/dsp/nv_oversampling.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <new>
#include <numbers>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#elif defined(__unix__) || defined(__APPLE__)
#include <sys/utsname.h>
#endif

#if defined(__SSE__) || defined(_M_X64)
#include <xmmintrin.h>
#endif

namespace {

bool observe_allocations{};
std::size_t ordinary_allocations{};

} // namespace

// Observe ordinary C++ allocations only, on this standalone single-threaded tool.
void* operator new(std::size_t size) {
    if (observe_allocations) {
        ++ordinary_allocations;
    }
    if (auto* pointer = std::malloc(std::max(size, std::size_t{1}))) {
        return pointer;
    }
    throw std::bad_alloc{};
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* pointer) noexcept { std::free(pointer); }
void operator delete[](void* pointer) noexcept { ::operator delete(pointer); }
void operator delete(void* pointer, std::size_t) noexcept { ::operator delete(pointer); }
void operator delete[](void* pointer, std::size_t) noexcept { ::operator delete(pointer); }

namespace {

using namespace amber_signal::dsp;
using Clock = std::chrono::steady_clock;
using Seconds = std::chrono::duration<double>;
using Inputs = std::array<NvNonlinearProcessor::InputChannel, 2>;
using Outputs = std::array<NvNonlinearProcessor::OutputChannel, 2>;

constexpr std::array rates{44100, 48000, 88200, 96000};
constexpr std::array blocks{1, 32, 64, 128, 256, 512, 1024};
constexpr std::array gain_names{"open", "330", "120"};
constexpr std::array search_names{"weighted", "energy", "balanced"};
constexpr std::array status_names{"converged", "model_domain", "singular", "no_descent",
                                  "iteration_limit"};

enum class Signal {
    silence,
    subnormal,
    tiny,
    sine,
    moderate,
    saturation,
    burst,
    recovery,
    automation,
    stress,
    failure,
    edge,
    sustained_failure,
    multitone,
    high_sine
};

struct Stimulus {
    std::string_view name;
    double peak_v;
    double hz;
    double seconds;
};
constexpr std::array stimuli{
    Stimulus{"silence", 0, 0, 0.1},
    Stimulus{"subnormal", 1e-308, 1000, 0.1},
    Stimulus{"tiny", 1e-9, 1000, 0.1},
    Stimulus{"sine", 100e-6, 1000, 0.1},
    Stimulus{"moderate", 0.05, 1000, 0.1},
    Stimulus{"saturation", 0.5, 1000, 0.1},
    Stimulus{"burst", 0.5, 1000, 0.4},
    Stimulus{"recovery", 0.5, 1000, 1.5},
    Stimulus{"automation", 0.02, 1000, 0.1},
    Stimulus{"stress", 0.3, 7000, 0.25},
    Stimulus{"failure", 100e-6, 1000, 0.05},
    Stimulus{"edge", 0.02, 0, 0.05},
    Stimulus{"sustained_failure", 100e-6, 1000, 0.05},
    Stimulus{"multitone", 0.20, 0, 0.25},
    Stimulus{"high_sine", 100e-6, 18000, 0.1},
};

struct Config {
    int rate{96000};
    std::size_t channels{1};
    std::size_t block{128};
    Signal signal{Signal::sine};
    NvGain gain{NvGain::shunt_120_ohms};
    NvIntegration method{NvIntegration::trapezoidal};
    NvSearch search{NvSearch::weighted_max};
    NvLinearSolve linear_solve{NvLinearSolve::dense};
    unsigned backtracks{10};
    double tolerance{1};
    double seconds{};
    std::optional<double> peak_v;
    std::size_t repeats{3};
};

const Stimulus& stimulus(Signal signal) { return stimuli.at(static_cast<std::size_t>(signal)); }

std::optional<double> thread_seconds() noexcept {
#if defined(_WIN32)
    FILETIME creation{}, exit{}, kernel{}, user{};
    if (GetThreadTimes(GetCurrentThread(), &creation, &exit, &kernel, &user) != 0) {
        const auto ticks = [](FILETIME t) {
            return (static_cast<std::uint64_t>(t.dwHighDateTime) << 32U) | t.dwLowDateTime;
        };
        return static_cast<double>(ticks(kernel) + ticks(user)) * 1e-7;
    }
#elif defined(CLOCK_THREAD_CPUTIME_ID)
    timespec stamp{};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &stamp) == 0) {
        return static_cast<double>(stamp.tv_sec) + static_cast<double>(stamp.tv_nsec) * 1e-9;
    }
#endif
    return std::nullopt;
}

const char* thread_clock_name() noexcept {
#if defined(_WIN32)
    return "GetThreadTimes";
#elif defined(CLOCK_THREAD_CPUTIME_ID)
    return "CLOCK_THREAD_CPUTIME_ID";
#else
    return "unavailable";
#endif
}

std::string metadata_value(const char* file, std::string_view field, char separator) {
    std::ifstream input(file);
    std::string line;
    while (std::getline(input, line)) {
        const auto at = line.find(separator);
        if (at == std::string::npos) {
            continue;
        }
        const auto end = line.find_last_not_of(" \t", at - 1);
        if (std::string_view{line}.substr(0, end + 1) == field) {
            auto value = line.substr(at + 1);
            const auto first = value.find_first_not_of(" \t\"");
            const auto last = value.find_last_not_of(" \t\"\r");
            if (first != std::string::npos) {
                return value.substr(first, last - first + 1);
            }
        }
    }
    return {};
}

void write_json_string(std::string_view value) {
    constexpr std::string_view hex = "0123456789abcdef";
    std::cout << '"';
    for (const char character : value) {
        const auto c = static_cast<unsigned char>(character);
        if (c == '"' || c == '\\') {
            std::cout << '\\' << character;
        } else if (c < 32U) {
            std::cout << "\\u00" << hex[c >> 4U] << hex[c & 15U];
        } else {
            std::cout << character;
        }
    }
    std::cout << '"';
}

void number(double value) {
    if (std::isfinite(value)) {
        std::cout << value;
    } else {
        std::cout << "null";
    }
}

void environment() {
    auto os = metadata_value("/etc/os-release", "PRETTY_NAME", '=');
    auto cpu = metadata_value("/proc/cpuinfo", "model name", ':');
    std::string platform = AMBER_NV_PLATFORM;
#if defined(_WIN32)
    std::array<char, 256> id{};
    const auto length =
        GetEnvironmentVariableA("PROCESSOR_IDENTIFIER", id.data(), static_cast<DWORD>(id.size()));
    if (length > 0 && length < id.size()) {
        cpu.assign(id.data(), length);
    }
#elif defined(__unix__) || defined(__APPLE__)
    utsname info{};
    if (uname(&info) == 0) {
        platform = std::string(info.sysname) + " " + info.release + " " + info.machine;
    }
#endif
    std::cout << "{\"schema\":\"amber-signal.nv-benchmark.v1\",\"type\":\"environment\",\"build\":";
    write_json_string(AMBER_NV_BUILD);
    std::cout << ",\"compiler\":";
    write_json_string(AMBER_NV_COMPILER);
    std::cout << ",\"platform\":";
    write_json_string(platform);
    std::cout << ",\"os_release\":";
    write_json_string(os);
    std::cout << ",\"cpu\":";
    write_json_string(cpu);
    std::cout << ",\"affinity\":";
    write_json_string(metadata_value("/proc/self/status", "Cpus_allowed_list", ':'));
    std::cout << ",\"logical_cpus\":" << std::thread::hardware_concurrency()
              << ",\"thread_clock\":";
    write_json_string(thread_clock_name());
    std::cout << ",\"wall_clock_period_ns\":"
              << 1e9 * static_cast<double>(Clock::period::num) /
                     static_cast<double>(Clock::period::den);
#if defined(__SSE__) || defined(_M_X64)
    const auto mxcsr = _mm_getcsr();
    std::cout << ",\"ftz\":" << ((mxcsr & 0x8000U) != 0) << ",\"daz\":" << ((mxcsr & 0x40U) != 0);
#endif
    // Empty wall brackets illustrate clock overhead; no subtraction is made.
    std::vector<double> empty;
    empty.reserve(1001);
    for (int i = 0; i < 1001; ++i) {
        const auto begin = Clock::now();
        const auto end = Clock::now();
        empty.push_back(1e9 * Seconds(end - begin).count());
    }
    std::nth_element(empty.begin(), empty.begin() + 500, empty.end());
    std::cout << ",\"empty_bracket_p50_ns\":" << empty[500] << "}\n";
}

double value_at(const Config& c, std::size_t frame) {
    const auto& spec = stimulus(c.signal);
    const double t = static_cast<double>(frame) / c.rate;
    double peak = c.peak_v.value_or(spec.peak_v);
    if (c.signal == Signal::burst || c.signal == Signal::recovery) {
        // Exactly the AS-15 fixed-step rendition of the corrected AS-09 burst.
        const double fraction =
            std::clamp(std::min((t - 0.050) * 1000, (0.151 - t) * 1000), 0.0, 1.0);
        peak = 0.0001 + fraction * (peak - 0.0001);
    } else if (c.signal == Signal::edge) {
        return t < 0.002 ? 0 : (t < 0.005 ? peak : (t < 0.008 ? -peak : 0));
    } else if (c.signal == Signal::sustained_failure && t >= 0.002 && t < 0.022) {
        return std::numeric_limits<double>::max();
    } else if (c.signal == Signal::failure && frame >= static_cast<std::size_t>(c.rate / 500) &&
               frame < static_cast<std::size_t>(c.rate / 500 + 3)) {
        return std::numeric_limits<double>::max();
    }
    if (c.signal == Signal::multitone) {
        return peak *
               (std::sin(2 * std::numbers::pi * 3000 * t) +
                std::sin(2 * std::numbers::pi * 9000 * t) +
                std::sin(2 * std::numbers::pi * 17000 * t)) /
               3;
    }
    return peak * std::sin(2 * std::numbers::pi * spec.hz * t);
}

struct Block {
    Inputs in;
    Outputs out;
    std::vector<NvGainEvent> events;
    std::size_t frames{};
};

struct Workload {
    explicit Workload(std::size_t frames) : input(frames) {
        for (auto& plane : output) {
            plane.resize(frames);
        }
    }

    explicit Workload(const Config& c)
        : Workload(static_cast<std::size_t>(
              std::llround(c.rate * (c.seconds > 0 ? c.seconds : stimulus(c.signal).seconds)))) {
        for (std::size_t i = 0; i < input.size(); ++i) {
            input[i] = value_at(c, i);
        }
        if (c.signal == Signal::automation) {
            constexpr std::array sequence{NvGain::open, NvGain::shunt_330_ohms,
                                          NvGain::shunt_120_ohms};
            const auto interval = static_cast<std::size_t>(c.rate * 0.003);
            for (std::size_t frame = 17, index = 0; frame < input.size();
                 frame += interval, ++index) {
                events.push_back({frame, sequence[index % sequence.size()]});
            }
        }
    }

    Block slice(std::size_t start, std::size_t frames, std::size_t& event) {
        // Values are identical for stereo but each input span owns a separate range.
        Block result{
            {std::span{input}.subspan(start, frames), std::span{right}.subspan(start, frames)},
            {std::span{output[0]}.subspan(start, frames),
             std::span{output[1]}.subspan(start, frames)},
            {},
            frames};
        while (event < events.size() && events[event].sample_offset < start + frames) {
            result.events.push_back({events[event].sample_offset - start, events[event].gain});
            ++event;
        }
        return result;
    }

    std::vector<double> input;
    std::vector<double> right;
    std::array<std::vector<double>, 2> output;
    std::vector<NvGainEvent> events;
};

template <class Processor> void prepare(Processor& engine, const Config& c) {
    NvSolverOptions options;
    options.integration = c.method;
    options.search = c.search;
    options.linear_solve = c.linear_solve;
    options.max_backtracks = c.backtracks;
    options.current_absolute *= c.tolerance;
    options.current_relative *= c.tolerance;
    options.voltage_absolute *= c.tolerance;
    options.voltage_relative *= c.tolerance;
    if (engine.prepare(static_cast<double>(c.rate), static_cast<ChannelLayout>(c.channels), c.gain,
                       options) != NvStatus::ok) {
        throw std::runtime_error("NV preparation failed");
    }
}

template <class Processor>
NvProcessResult process(Processor& processor, const Block& block, std::size_t channels) noexcept {
    return processor.process(std::span{block.in}.first(channels),
                             std::span{block.out}.first(channels), block.events);
}

void verify_result(const NvProcessResult& result) {
    if ((result.status != NvStatus::ok && result.status != NvStatus::recovered_samples) ||
        result.non_finite_inputs != 0) {
        throw std::runtime_error("processor rejected benchmark input or configuration");
    }
}

struct Failure {
    std::size_t frame;
    std::size_t channel;
    NvStepStatus reason;
    double output_v;
    double accepted_u_v;
    unsigned solves;
    double residual_a;
};

struct Diagnostics {
    std::array<std::size_t, 33> solve_counts{};
    std::array<std::size_t, 32 * 12 + 1> backtrack_counts{};
    std::array<std::size_t, status_names.size()> statuses{};
    std::vector<Failure> first_failures;
    std::optional<std::size_t> last_failed_frame;
    std::size_t allocs{};
    std::size_t backtracks{};
    std::size_t subnormal_input{};
    std::size_t subnormal_output{};
    std::size_t subnormal_u{};
    std::size_t held{};
    std::size_t resumed{};
    std::size_t max_failure_run{};
    std::size_t replay_failures{};
    std::size_t replay_mismatches{};
    std::size_t non_finite_output{};
    std::size_t non_finite_diagnostics{};
    double min_pivot{1};
    double accepted_residual{};
    double accepted_scaled{};
    double max_residual{};
    double max_scaled_residual{};
    double backward_error{};
    double max_resume_jump{};
};

Diagnostics diagnose(NvNonlinearProcessor& engine, const Config& c, const Workload& work) {
    Diagnostics result;
    result.first_failures.reserve(16);
    engine.reset();
    std::array<std::size_t, 2> failure_run{};
    std::array<double, 2> previous_u{}, previous_p{};
    std::size_t event{};
    ordinary_allocations = 0;
    for (std::size_t frame = 0; frame < work.input.size(); ++frame) {
        std::array<double, 2> output{};
        const auto left = std::span{work.input}.subspan(frame, 1);
        const auto right = std::span{work.right}.subspan(frame, 1);
        const Inputs in{left, right};
        const Outputs out{std::span{output}.first(1), std::span{output}.last(1)};
        NvGainEvent local{};
        std::span<const NvGainEvent> updates;
        if (event < work.events.size() && work.events[event].sample_offset == frame) {
            local = {0, work.events[event++].gain};
            updates = std::span{&local, 1};
        }
        observe_allocations = true;
        const auto step = engine.process(std::span{in}.first(c.channels),
                                         std::span{out}.first(c.channels), updates);
        observe_allocations = false;
        verify_result(step);
        result.replay_failures += step.failed_steps;
        for (std::size_t ch = 0; ch < c.channels; ++ch) {
            const auto report = engine.last_step(ch).value();
            const auto u = engine.input_terminal_voltage(ch).value();
            ++result.solve_counts.at(report.solves);
            ++result.statuses.at(static_cast<std::size_t>(report.status));
            result.backtracks += report.backtracks;
            ++result.backtrack_counts.at(report.backtracks);
            if (report.solves != 0) {
                result.min_pivot = std::min(result.min_pivot, report.min_scaled_pivot);
            }
            result.non_finite_diagnostics +=
                !std::isfinite(report.max_residual_a) || !std::isfinite(report.scaled_residual);
            result.max_residual = std::max(result.max_residual, report.max_residual_a);
            result.max_scaled_residual =
                std::max(result.max_scaled_residual, report.scaled_residual);
            result.backward_error = std::max(result.backward_error, report.linear_backward_error);
            result.subnormal_input += std::fpclassify(in[ch][0]) == FP_SUBNORMAL;
            result.subnormal_output += std::fpclassify(output[ch]) == FP_SUBNORMAL;
            result.subnormal_u += std::fpclassify(u) == FP_SUBNORMAL;
            result.non_finite_output += !std::isfinite(output[ch]) || !std::isfinite(u);
            result.replay_mismatches += std::bit_cast<std::uint64_t>(output[ch]) !=
                                        std::bit_cast<std::uint64_t>(work.output[ch][frame]);
            if (report.status != NvStepStatus::converged) {
                result.last_failed_frame = frame;
                result.held += output[ch] == previous_p[ch] && u == previous_u[ch];
                result.max_failure_run = std::max(result.max_failure_run, ++failure_run[ch]);
                if (result.first_failures.size() < 16) {
                    result.first_failures.push_back({frame, ch, report.status, output[ch], u,
                                                     report.solves, report.max_residual_a});
                }
            } else {
                result.accepted_scaled = std::max(result.accepted_scaled, report.scaled_residual);
                result.accepted_residual =
                    std::max(result.accepted_residual, report.max_residual_a);
                if (failure_run[ch] != 0) {
                    ++result.resumed;
                    result.max_resume_jump =
                        std::max(result.max_resume_jump, std::abs(output[ch] - previous_p[ch]));
                    failure_run[ch] = 0;
                }
            }
            previous_p[ch] = output[ch];
            previous_u[ch] = u;
        }
    }
    result.allocs = ordinary_allocations;
    return result;
}

double quantile(const std::vector<double>& sorted, double percentile) {
    const auto index =
        static_cast<std::size_t>(std::ceil(percentile * static_cast<double>(sorted.size())));
    return sorted[index - 1];
}

void stats(std::vector<double> samples, double multiplier = 1) {
    if (samples.empty()) {
        std::cout << "null";
        return;
    }
    std::sort(samples.begin(), samples.end());
    std::cout << "{\"p50\":" << multiplier * quantile(samples, 0.5)
              << ",\"p95\":" << multiplier * quantile(samples, 0.95)
              << ",\"p99\":" << multiplier * quantile(samples, 0.99)
              << ",\"max\":" << multiplier * samples.back() << '}';
}

std::uint64_t fingerprint(const Workload& work, std::size_t channels) {
    std::uint64_t hash = 14695981039346656037ULL;
    for (std::size_t ch = 0; ch < channels; ++ch) {
        for (double voltage : work.output[ch]) {
            auto bits = std::bit_cast<std::uint64_t>(voltage);
            for (int byte = 0; byte < 8; ++byte) {
                hash = (hash ^ (bits & 255U)) * 1099511628211ULL;
                bits >>= 8U;
            }
        }
    }
    return hash;
}

struct Timing {
    std::size_t run;
    std::size_t block;
    std::size_t frames;
    double wall;
    std::optional<double> thread;
};

void report(const Config& c, const Workload& work, const Diagnostics* diagnostics,
            const std::vector<Timing>& times, std::uint64_t digest, bool repeats_match,
            std::string_view path = {}, std::size_t solver_ratio = 1) {
    const double duration = static_cast<double>(work.input.size()) / c.rate;
    std::cout << "{\"type\":\"case\",\"signal\":";
    write_json_string(stimulus(c.signal).name);
    if (!path.empty()) {
        std::cout << ",\"path\":";
        write_json_string(path);
        std::cout << ",\"internal_rate_hz\":"
                  << static_cast<double>(c.rate) * static_cast<double>(solver_ratio);
    }
    std::cout << ",\"rate_hz\":" << c.rate << ",\"channels\":" << c.channels
              << ",\"block_frames\":" << c.block << ",\"frames\":" << work.input.size()
              << ",\"repeats\":" << c.repeats << ",\"seconds_per_render\":" << duration
              << ",\"peak_v\":" << c.peak_v.value_or(stimulus(c.signal).peak_v)
              << ",\"tone_hz\":" << stimulus(c.signal).hz << ",\"gain\":";
    write_json_string(gain_names.at(static_cast<std::size_t>(c.gain)));
    std::cout << ",\"method\":";
    write_json_string(c.method == NvIntegration::backward_euler ? "be" : "trap");
    std::cout << ",\"linear\":\""
              << (c.linear_solve == NvLinearSolve::dense        ? "dense"
                  : c.linear_solve == NvLinearSolve::exact_zero ? "exact-zero"
                                                                : "schur")
              << "\"";
    std::cout << ",\"search\":";
    write_json_string(search_names.at(static_cast<std::size_t>(c.search)));
    std::cout << ",\"tolerance_scale\":" << c.tolerance << ",\"backtrack_cap\":" << c.backtracks
              << ",\"warmup_frames\":"
              << std::min(work.input.size(), static_cast<std::size_t>(c.rate / 100))
              << ",\"timed_blocks\":" << times.size() << ",\"repeats_match\":" << repeats_match
              << ",\"output_digest\":\"" << std::hex << digest << std::dec << "\"";

    std::vector<double> wall, cpu, ratios, cpu_ratios, uninterrupted;
    std::vector<double> wall_runs(c.repeats), cpu_runs(c.repeats);
    std::size_t wall_missed{}, cpu_missed{}, gaps{};
    std::cout << ",\"wall_thread_gap_outliers\":[";
    for (const auto& t : times) {
        const double deadline = static_cast<double>(t.frames) / c.rate;
        wall.push_back(t.wall);
        ratios.push_back(t.wall / deadline);
        wall_runs[t.run] += t.wall;
        wall_missed += t.wall > deadline;
        if (t.thread) {
            cpu.push_back(*t.thread);
            cpu_ratios.push_back(*t.thread / deadline);
            cpu_runs[t.run] += *t.thread;
            cpu_missed += *t.thread > deadline;
            if (t.wall - *t.thread > std::max(50e-6, 0.1 * t.wall)) {
                if (gaps++ != 0) {
                    std::cout << ',';
                }
                std::cout << "{\"run\":" << t.run << ",\"block\":" << t.block
                          << ",\"frames\":" << t.frames << ",\"wall_us\":" << t.wall * 1e6
                          << ",\"thread_us\":" << *t.thread * 1e6 << '}';
            } else {
                uninterrupted.push_back(t.wall);
            }
        }
    }
    std::cout << "],\"wall_block_us\":";
    stats(wall, 1e6);
    std::cout << ",\"thread_block_us\":";
    stats(cpu, 1e6);
    std::cout << ",\"wall_without_flagged_gap_us\":";
    stats(uninterrupted, 1e6);
    std::cout << ",\"wall_deadline_ratio\":";
    stats(ratios);
    std::cout << ",\"thread_deadline_ratio\":";
    stats(cpu_ratios);
    std::cout << ",\"wall_over_deadline\":" << wall_missed << ",\"thread_over_deadline\":";
    if (cpu.empty()) {
        std::cout << "null";
    } else {
        std::cout << cpu_missed;
    }
    std::cout << ",\"wall_render_s\":";
    stats(wall_runs);
    std::cout << ",\"thread_render_s\":";
    stats(cpu.size() == times.size() ? cpu_runs : std::vector<double>{});
    std::cout << ",\"render_times_s\":[";
    for (std::size_t i = 0; i < wall_runs.size(); ++i) {
        if (i != 0) {
            std::cout << ',';
        }
        std::cout << "{\"wall\":" << wall_runs[i] << ",\"thread\":";
        number(cpu.size() == times.size() ? cpu_runs[i] : std::numeric_limits<double>::quiet_NaN());
        std::cout << '}';
    }
    std::cout << ']';
    const auto played = duration * static_cast<double>(c.repeats);
    std::cout << ",\"wall_seconds_per_audio_second\":"
              << std::accumulate(wall_runs.begin(), wall_runs.end(), 0.0) / played
              << ",\"thread_seconds_per_audio_second\":";
    if (cpu.size() != times.size()) {
        std::cout << "null";
    } else {
        std::cout << std::accumulate(cpu_runs.begin(), cpu_runs.end(), 0.0) / played;
    }

    if (diagnostics == nullptr) {
        std::cout << ",\"render_status\":\"filter_only\"}\n";
        return;
    }
    const auto& diag = *diagnostics;
    const auto samples = work.input.size() * c.channels * solver_ratio;
    const auto effort_quantile = [samples](const auto& histogram, std::size_t percent) {
        const auto rank = (samples * percent + 99) / 100;
        std::size_t total{};
        for (std::size_t i = 0; i < histogram.size(); ++i) {
            total += histogram[i];
            if (total >= rank) {
                return i;
            }
        }
        return histogram.size();
    };
    const auto effort = [&effort_quantile](const auto& histogram) {
        std::cout << "{\"p50\":" << effort_quantile(histogram, 50)
                  << ",\"p95\":" << effort_quantile(histogram, 95)
                  << ",\"p99\":" << effort_quantile(histogram, 99)
                  << ",\"max\":" << effort_quantile(histogram, 100) << '}';
    };
    std::cout << ",\"backtrack_quantiles\":";
    effort(diag.backtrack_counts);
    std::cout << ",\"max_accepted_scaled_kcl\":" << diag.accepted_scaled
              << ",\"numerics\":{\"sample_channels\":" << samples << ",\"newton_solves\":";
    effort(diag.solve_counts);
    std::cout << ",\"backtracks\":" << diag.backtracks
              << ",\"replay_mismatches\":" << diag.replay_mismatches
              << ",\"ordinary_allocations\":" << diag.allocs
              << ",\"non_finite_output\":" << diag.non_finite_output
              << ",\"subnormal_input\":" << diag.subnormal_input
              << ",\"subnormal_output\":" << diag.subnormal_output
              << ",\"subnormal_u\":" << diag.subnormal_u << ",\"min_scaled_pivot\":";
    number(effort_quantile(diag.solve_counts, 100) == 0 ? std::numeric_limits<double>::quiet_NaN()
                                                        : diag.min_pivot);
    std::cout << ",\"max_accepted_residual_a\":" << diag.accepted_residual
              << ",\"max_residual_a\":";
    number(diag.max_residual);
    std::cout << ",\"max_scaled_residual\":";
    number(diag.max_scaled_residual);
    std::cout << ",\"non_finite_residual_reports\":" << diag.non_finite_diagnostics
              << ",\"max_linear_backward_error\":" << diag.backward_error
              << ",\"failed_samples\":" << diag.replay_failures
              << ",\"held_output_and_u\":" << diag.held << ",\"resumes\":" << diag.resumed
              << ",\"max_failed_frames_per_channel\":" << diag.max_failure_run
              << ",\"max_resume_jump_v\":" << diag.max_resume_jump << ",\"last_failed_frame\":";
    if (diag.last_failed_frame) {
        std::cout << *diag.last_failed_frame;
    } else {
        std::cout << "null";
    }
    std::cout << ",\"status_counts\":{";
    for (std::size_t i = 0; i < status_names.size(); ++i) {
        if (i != 0) {
            std::cout << ',';
        }
        write_json_string(status_names[i]);
        std::cout << ':' << diag.statuses[i];
    }
    std::cout << "},\"first_failures\":[";
    for (std::size_t i = 0; i < diag.first_failures.size(); ++i) {
        const auto& f = diag.first_failures[i];
        if (i != 0) {
            std::cout << ',';
        }
        std::cout << "{\"frame\":" << f.frame << ",\"seconds\":"
                  << static_cast<double>(f.frame) / (c.rate * static_cast<double>(solver_ratio))
                  << ",\"channel\":" << f.channel << ",\"reason\":";
        write_json_string(status_names.at(static_cast<std::size_t>(f.reason)));
        std::cout << ",\"output_v\":" << f.output_v << ",\"accepted_u_v\":" << f.accepted_u_v
                  << ",\"solves\":" << f.solves << ",\"residual_a\":";
        number(f.residual_a);
        std::cout << '}';
    }
    std::cout << "]},\"render_status\":";
    write_json_string(diag.replay_failures == 0 ? "converged" : "failed_steps");
    std::cout << "}\n";
}

std::vector<Block> layout_for(Workload& workload, std::size_t frames_per_block) {
    std::vector<Block> layout;
    std::size_t offset{}, event{};
    while (offset < workload.input.size()) {
        const auto count = std::min(frames_per_block, workload.input.size() - offset);
        layout.push_back(workload.slice(offset, count, event));
        offset += count;
    }
    return layout;
}

struct Measurement {
    std::vector<Timing> times;
    std::uint64_t digest{};
    bool repeats_match{true};
    std::size_t failures{};
};

template <class Reset, class Render>
Measurement measure(const Config& c, const std::vector<Block>& layout, const Workload& output,
                    bool timed, Reset reset, Render render) {
    Measurement measured;
    auto& [times, digest, repeats_match, initial_failures] = measured;
    times.reserve(c.repeats * layout.size());
    for (std::size_t repeat = 0; repeat < c.repeats; ++repeat) {
        reset();
        std::size_t failed{};
        for (std::size_t b = 0; b < layout.size(); ++b) {
            NvProcessResult result{NvStatus::ok};
            if (timed) {
                const auto cpu_start = thread_seconds();
                const auto wall_start = Clock::now();
                result = render(b);
                const auto wall_end = Clock::now();
                const auto cpu_end = thread_seconds();
                std::optional<double> cpu_elapsed;
                if (cpu_start && cpu_end) {
                    cpu_elapsed = std::max(0.0, *cpu_end - *cpu_start);
                }
                times.push_back({repeat, b, layout[b].frames,
                                 Seconds(wall_end - wall_start).count(), cpu_elapsed});
            } else {
                result = render(b);
            }
            verify_result(result);
            failed += result.failed_steps;
        }
        const auto current = fingerprint(output, c.channels);
        if (repeat == 0) {
            digest = current;
            initial_failures = failed;
        }
        repeats_match &= digest == current && initial_failures == failed;
    }
    return measured;
}

void verify_replay(const Measurement& measured, const Diagnostics& diag) {
    const auto typed_failed =
        diag.statuses[1] + diag.statuses[2] + diag.statuses[3] + diag.statuses[4];
    if (!measured.repeats_match || diag.replay_mismatches != 0 || diag.allocs != 0 ||
        typed_failed != diag.replay_failures || measured.failures != diag.replay_failures ||
        diag.held != diag.replay_failures || diag.non_finite_output != 0) {
        throw std::runtime_error("render, failure-policy or allocation invariant failed");
    }
}

void write_waveforms(std::string_view path, const Workload& host,
                     const Workload* internal = nullptr) {
    if (path.empty()) {
        return;
    }
    std::ofstream file{std::string{path}};
    file.exceptions(std::ios::failbit | std::ios::badbit);
    file.imbue(std::locale::classic());
    file << std::setprecision(17) << "g,p";
    if (internal != nullptr) {
        file << ",g_even,g_odd,p_even,p_odd";
    }
    file << '\n';
    for (std::size_t n = 0; n < host.input.size(); ++n) {
        file << host.input[n] << ',' << host.output[0][n];
        if (internal != nullptr) {
            file << ',' << internal->input[2 * n] << ',' << internal->input[2 * n + 1] << ','
                 << internal->output[0][2 * n] << ',' << internal->output[0][2 * n + 1];
        }
        file << '\n';
    }
    file.flush();
}

Diagnostics run(const Config& c, bool timed, std::string_view dump = {}) {
    Workload work(c);
    // Exact stereo requires distinct input ranges because NV rejects cross-plane aliasing.
    work.right = work.input;
    const auto layout = layout_for(work, c.block);
    NvNonlinearProcessor engine;
    prepare(engine, c);
    std::size_t event{};
    const auto warmup =
        work.slice(0, std::min(work.input.size(), static_cast<std::size_t>(c.rate / 100)), event);
    verify_result(process(engine, warmup, c.channels));

    const auto measured = measure(
        c, layout, work, timed, [&] { engine.reset(); },
        [&](std::size_t b) { return process(engine, layout[b], c.channels); });
    const auto diag = diagnose(engine, c, work);
    verify_replay(measured, diag);
    if (timed) {
        report(c, work, &diag, measured.times, measured.digest, measured.repeats_match);
    }
    write_waveforms(dump, work);
    return diag;
}

void run_oversampled(const Config& c, std::string_view dump) {
    Workload host(c);
    host.right = host.input;
    const auto layout = layout_for(host, c.block);
    research::NvOversampledProcessor chain;
    prepare(chain, c);
    std::size_t event{};
    const auto warmup_frames = std::min(host.input.size(), static_cast<std::size_t>(c.rate / 100));
    const auto warmup = host.slice(0, warmup_frames, event);
    verify_result(process(chain, warmup, c.channels));
    const auto full = measure(
        c, layout, host, true, [&] { chain.reset(); },
        [&](std::size_t b) { return process(chain, layout[b], c.channels); });

    Workload high(2 * host.input.size());
    research::detail::Interpolator2x up;
    for (std::size_t n = 0; n < host.input.size(); ++n) {
        const auto pair = up.push(host.input[n]);
        high.input[2 * n] = pair[0];
        high.input[2 * n + 1] = pair[1];
    }
    high.right = high.input;
    for (const auto& change : host.events) {
        const auto index =
            2 * change.sample_offset + research::NvOversampledProcessor::interpolation_delay_ticks;
        if (index < high.input.size()) {
            high.events.push_back({index, change.gain});
        }
    }
    auto high_config = c;
    high_config.rate *= 2;
    auto high_layout = layout_for(high, 2 * c.block);
    for (auto& block : high_layout) {
        // Count host frames in the deadline brackets for the 2x solver too.
        block.frames /= 2;
    }
    NvNonlinearProcessor solver;
    prepare(solver, high_config);
    event = 0;
    verify_result(process(solver, high.slice(0, 2 * warmup_frames, event), c.channels));
    const auto circuit = measure(
        c, high_layout, high, true, [&] { solver.reset(); },
        [&](std::size_t b) { return process(solver, high_layout[b], c.channels); });
    const auto diag = diagnose(solver, high_config, high);
    verify_replay(circuit, diag);

    // Independent one-host-frame partition replay of the wrapper, using the
    // ordinary allocation hook only outside timed calls.
    chain.reset();
    event = 0;
    std::size_t replay_failures{}, replay_mismatches{};
    ordinary_allocations = 0;
    for (std::size_t n = 0; n < host.input.size(); ++n) {
        const Inputs in{std::span{host.input}.subspan(n, 1), std::span{host.right}.subspan(n, 1)};
        std::array<double, 2> scratch{};
        const Outputs out{std::span{scratch}.first(1), std::span{scratch}.last(1)};
        NvGainEvent change{};
        std::span<const NvGainEvent> events;
        if (event < host.events.size() && host.events[event].sample_offset == n) {
            change = {0, host.events[event++].gain};
            events = std::span{&change, 1};
        }
        observe_allocations = true;
        const auto result = chain.process(std::span{in}.first(c.channels),
                                          std::span{out}.first(c.channels), events);
        observe_allocations = false;
        verify_result(result);
        replay_failures += result.failed_steps;
        for (std::size_t ch = 0; ch < c.channels; ++ch) {
            replay_mismatches += std::bit_cast<std::uint64_t>(scratch[ch]) !=
                                 std::bit_cast<std::uint64_t>(host.output[ch][n]);
        }
    }
    if (!full.repeats_match || full.failures != diag.replay_failures ||
        replay_failures != full.failures || replay_mismatches != 0 || ordinary_allocations != 0) {
        throw std::runtime_error("oversampled partition, failure or allocation invariant failed");
    }

    Workload filtered(host.input.size());
    std::array<research::detail::Interpolator2x, 2> interpolation{};
    std::array<research::detail::Decimator2x, 2> decimation{};
    std::size_t offset{};
    std::array<std::vector<double>, 2> filter_input{std::vector<double>(high.input.size()),
                                                    std::vector<double>(high.input.size())};
    const auto filter_block = [&](std::size_t count) {
        for (std::size_t ch = 0; ch < c.channels; ++ch) {
            const auto& drive = ch == 0 ? host.input : host.right;
            for (std::size_t n = offset; n < offset + count; ++n) {
                const auto pair = interpolation[ch].push(drive[n]);
                // Save interpolants for the exact comparison outside the timed interval.
                filter_input[ch][2 * n] = pair[0];
                filter_input[ch][2 * n + 1] = pair[1];
            }
            for (std::size_t n = offset; n < offset + count; ++n) {
                filtered.output[ch][n] =
                    decimation[ch].push({high.output[ch][2 * n], high.output[ch][2 * n + 1]});
            }
        }
        offset += count;
        return NvProcessResult{NvStatus::ok};
    };
    (void)filter_block(warmup_frames);
    const auto filters = measure(
        c, layout, filtered, true,
        [&] {
            offset = 0;
            interpolation = {};
            decimation = {};
        },
        [&](std::size_t b) { return filter_block(layout[b].frames); });
    if (!filters.repeats_match || full.digest != filters.digest || filter_input[0] != high.input ||
        (c.channels == 2 && filter_input[1] != high.right)) {
        throw std::runtime_error("independent interpolation, solver and decimator replay differs");
    }
    report(c, host, &diag, full.times, full.digest, full.repeats_match, "2x", 2);
    report(c, host, &diag, circuit.times, circuit.digest, circuit.repeats_match, "solver_2x", 2);
    report(c, host, nullptr, filters.times, filters.digest, filters.repeats_match, "filters", 2);
    write_waveforms(dump, host, &high);
}

void self_test() {
    Config c;
    c.rate = 48000;
    c.channels = 2;
    c.block = 17;
    c.repeats = 2;
    c.seconds = 0.015;
    c.signal = Signal::automation;
    const auto automation = run(c, false);
    c.signal = Signal::failure;
    const auto failure = run(c, false);
    c.signal = Signal::silence;
    const auto silence = run(c, false);
    if (automation.replay_failures != 0 || failure.replay_failures != 6 || failure.resumed != 2 ||
        silence.solve_counts[0] != 1440 || silence.replay_failures != 0) {
        throw std::runtime_error("deterministic benchmark fixture check failed");
    }
}

void suite(Config c) {
    for (int rate : rates) {
        c.rate = rate;
        for (std::size_t channels : {1U, 2U}) {
            c.channels = channels;
            for (const auto block : blocks) {
                c.block = static_cast<std::size_t>(block);
                c.signal = Signal::sine;
                run(c, true);
            }
            c.block = 128;
            for (auto signal : {Signal::silence, Signal::subnormal, Signal::tiny, Signal::moderate,
                                Signal::saturation, Signal::burst, Signal::recovery,
                                Signal::automation, Signal::stress}) {
                c.signal = signal;
                c.method = signal == Signal::recovery ? NvIntegration::backward_euler
                                                      : NvIntegration::trapezoidal;
                run(c, true);
            }
        }
    }
    c.rate = 96000;
    c.channels = 1;
    c.block = 128;
    c.method = NvIntegration::trapezoidal;
    c.signal = Signal::burst;
    for (double tolerance : {0.5, 0.1, 10.0}) {
        c.tolerance = tolerance;
        run(c, true);
    }
    c.tolerance = 1;
    c.backtracks = 0;
    run(c, true);
    c.backtracks = 10;
    c.method = NvIntegration::backward_euler;
    run(c, true);
    c.method = NvIntegration::trapezoidal;
    c.signal = Signal::failure;
    run(c, true);
}

template <class Number> Number parse(std::string_view token) {
    Number result{};
    const auto r = std::from_chars(token.data(), token.data() + token.size(), result);
    if (r.ec != std::errc{} || r.ptr != token.data() + token.size()) {
        throw std::invalid_argument("invalid numeric argument");
    }
    return result;
}

void usage() {
    std::cout << "nv_benchmark [--suite | --self-test] [--repeats N]\n"
                 "  --rate 44100|48000|88200|96000 --channels 1|2 --block FRAMES\n"
                 "  --signal "
                 "silence|subnormal|tiny|sine|moderate|saturation|burst|recovery|automation|stress|"
                 "failure|edge|sustained_failure|multitone|high_sine\n"
                 "  --gain open|330|120 --method be|trap --seconds SECONDS --peak-v VOLTS\n"
                 "  --tolerance-scale X --backtracks N --search weighted|energy|balanced\n"
                 "  --linear dense|exact-zero|schur --oversampled (44.1/48 kHz) --dump PATH (left "
                 "waveform CSV)\n";
}

} // namespace

int main(int argc, char** argv) {
    std::cout.imbue(std::locale::classic());
    std::cout << std::setprecision(10) << std::boolalpha;
    try {
        std::cout.exceptions(std::ios::badbit | std::ios::failbit);
        if (argc == 2 && std::string_view{argv[1]} == "--self-test") {
            self_test();
            return EXIT_SUCCESS;
        }
        Config c;
        bool all = false;
        bool has_case_arguments = false;
        bool oversampled = false;
        std::string_view dump;
        for (int i = 1; i < argc; ++i) {
            const std::string_view flag{argv[i]};
            if (flag == "--help") {
                usage();
                return EXIT_SUCCESS;
            }
            if (flag == "--suite") {
                all = true;
                continue;
            }
            if (flag == "--oversampled") {
                oversampled = true;
                has_case_arguments = true;
                continue;
            }
            if (++i == argc) {
                throw std::invalid_argument("missing option value");
            }
            const std::string_view value{argv[i]};
            has_case_arguments |= flag != "--repeats" && flag != "--search" && flag != "--linear";
            if (flag == "--dump") {
                dump = value;
            } else if (flag == "--rate") {
                c.rate = parse<int>(value);
            } else if (flag == "--channels") {
                c.channels = parse<std::size_t>(value);
            } else if (flag == "--block") {
                c.block = parse<std::size_t>(value);
            } else if (flag == "--repeats") {
                c.repeats = parse<std::size_t>(value);
            } else if (flag == "--seconds") {
                c.seconds = parse<double>(value);
                if (!(c.seconds >= 0.001 && c.seconds <= 30)) {
                    throw std::invalid_argument("seconds outside 0.001 to 30");
                }
            } else if (flag == "--peak-v") {
                c.peak_v = parse<double>(value);
                if (!(*c.peak_v >= 0 && *c.peak_v <= 10)) {
                    throw std::invalid_argument("peak voltage outside 0–10 V");
                }
            } else if (flag == "--tolerance-scale") {
                c.tolerance = parse<double>(value);
            } else if (flag == "--backtracks") {
                c.backtracks = parse<unsigned>(value);
            } else if (flag == "--linear") {
                if (value != "dense" && value != "exact-zero" && value != "schur") {
                    throw std::invalid_argument("unknown linear solver");
                }
                c.linear_solve = value == "dense"        ? NvLinearSolve::dense
                                 : value == "exact-zero" ? NvLinearSolve::exact_zero
                                                         : NvLinearSolve::passive_schur;
            } else if (flag == "--search") {
                const auto it = std::find(search_names.begin(), search_names.end(), value);
                if (it == search_names.end()) {
                    throw std::invalid_argument("unknown search policy");
                }
                c.search = static_cast<NvSearch>(it - search_names.begin());
            } else if (flag == "--signal") {
                const auto it = std::find_if(stimuli.begin(), stimuli.end(),
                                             [value](const auto& s) { return s.name == value; });
                if (it == stimuli.end()) {
                    throw std::invalid_argument("unknown signal");
                }
                c.signal = static_cast<Signal>(it - stimuli.begin());
            } else if (flag == "--gain") {
                const auto it = std::find(gain_names.begin(), gain_names.end(), value);
                if (it == gain_names.end()) {
                    throw std::invalid_argument("unknown gain");
                }
                c.gain = static_cast<NvGain>(it - gain_names.begin());
            } else if (flag == "--method" && (value == "be" || value == "trap")) {
                c.method =
                    value == "be" ? NvIntegration::backward_euler : NvIntegration::trapezoidal;
            } else {
                throw std::invalid_argument("unknown option or value");
            }
        }
        if (std::find(rates.begin(), rates.end(), c.rate) == rates.end() || c.channels < 1 ||
            c.channels > 2 || c.block == 0 || c.block > 8192 || c.repeats == 0 || c.repeats > 20 ||
            !(c.tolerance >= 0.001 && c.tolerance <= 100) || c.backtracks > 12 ||
            (c.peak_v && (c.signal == Signal::silence || c.signal == Signal::burst ||
                          c.signal == Signal::recovery || c.signal == Signal::failure)) ||
            (all && has_case_arguments) || (oversampled && c.rate != 44100 && c.rate != 48000)) {
            throw std::invalid_argument("unsupported configuration (see --help)");
        }
        environment();
        if (all) {
            suite(c);
        } else if (oversampled) {
            run_oversampled(c, dump);
        } else {
            run(c, true, dump);
        }
        std::cout.flush();
    } catch (const std::exception& error) {
        std::cerr << "nv_benchmark: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
