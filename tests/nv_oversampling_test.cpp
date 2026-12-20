#include "amber_signal/dsp/nv_oversampling.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <numbers>
#include <span>
#include <string_view>

namespace {

using namespace amber_signal::dsp;
using namespace amber_signal::dsp::research;
using Filter = std::array<double, 63>;
using Input = NvOversampledProcessor::InputChannel;
using Output = NvOversampledProcessor::OutputChannel;

void require(bool valid, std::string_view message) {
    if (!valid) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

double i0(double x) {
    double term = 1;
    double sum = term;
    for (unsigned order = 1; order <= 40; ++order) {
        const double ratio = x / (2 * order);
        term *= ratio * ratio;
        sum += term;
    }
    return sum;
}

Filter reference_filter() {
    Filter taps{};
    constexpr int center = 31;
    constexpr double beta = 8.6;
    double sum{};
    for (int d = -center; d <= center; d += 2) {
        const double radius = static_cast<double>(d) / center;
        const double angle = std::numbers::pi * d;
        const auto i = static_cast<std::size_t>(d + center);
        taps[i] =
            std::sin(angle / 2) / angle * i0(beta * std::sqrt(1 - radius * radius)) / i0(beta);
        sum += taps[i];
    }
    for (auto& coefficient : taps) {
        coefficient *= 0.5 / sum;
    }
    taps[center] = 0.5;
    return taps;
}

template <std::size_t frames>
double convolution(const std::array<double, frames>& x, const Filter& h, std::size_t n) {
    double y{};
    for (std::size_t k = 0; k < h.size() && k <= n; ++k) {
        y += h[k] * x[n - k];
    }
    return y;
}

void filter_response() {
    using research::detail::Decimator2x;
    using research::detail::Interpolator2x;
    const auto expected = reference_filter();
    Filter measured{};
    Interpolator2x impulse;
    for (std::size_t n = 0; n < 32; ++n) {
        const auto pair = impulse.push(n == 0 ? 1 : 0);
        measured[2 * n] = pair[0] / 2;
        if (2 * n + 1 < measured.size()) {
            measured[2 * n + 1] = pair[1] / 2;
        } else {
            require(pair[1] == 0, "odd phase outlasted the FIR");
        }
    }
    for (std::size_t k = 0; k < expected.size(); ++k) {
        require(std::abs(measured[k] - expected[k]) < 2e-16, "FIR differs from Kaiser design");
        require(measured[k] == measured[62 - k], "linear-phase symmetry");
    }
    for (int frequency = 0; frequency <= 44100; frequency += 10) {
        const double omega = 2 * std::numbers::pi * frequency / 88200;
        double zero_phase{};
        for (std::size_t k = 0; k < measured.size(); ++k) {
            zero_phase += measured[k] * std::cos(omega * (static_cast<double>(k) - 31));
        }
        if (frequency <= 18000) {
            require(zero_phase > 0 && std::abs(20 * std::log10(zero_phase)) < 0.0005,
                    "18 kHz passband magnitude or phase");
        }
        if (frequency >= 26100) {
            require(std::abs(zero_phase) < 5.1e-5, "stopband rejection below 85 dB");
        }
    }

    std::array<double, 256> zero_stuffed{}, high{};
    Interpolator2x up;
    Decimator2x down;
    for (std::size_t n = 0; n < zero_stuffed.size() / 2; ++n) {
        zero_stuffed[2 * n] = std::sin(0.36 * static_cast<double>(n)) + (n % 3 == 0 ? 0.1 : 0);
        const auto pair = up.push(zero_stuffed[2 * n]);
        require(std::abs(pair[0] - 2 * convolution(zero_stuffed, expected, 2 * n)) < 2e-15 &&
                    std::abs(pair[1] - 2 * convolution(zero_stuffed, expected, 2 * n + 1)) < 2e-15,
                "polyphase interpolation differs from zero-stuffed convolution");
        high[2 * n] = pair[0];
        high[2 * n + 1] = pair[1];
        const double output = down.push(pair);
        require(std::abs(output - convolution(high, expected, 2 * n)) < 2e-15,
                "decimation differs from full-rate convolution");
    }
    Interpolator2x up_delay;
    Decimator2x down_delay;
    double largest{};
    std::size_t index{};
    for (std::size_t n = 0; n < 64; ++n) {
        const auto result = down_delay.push(up_delay.push(n == 0 ? 1 : 0));
        if (std::abs(result) > largest) {
            largest = std::abs(result);
            index = n;
        }
    }
    require(index == NvOversampledProcessor::latency_frames, "FIR round-trip delay");
}

void partition_and_mapping() {
    constexpr std::size_t count = 401;
    for (double rate : {44100.0, 48000.0}) {
        NvOversampledProcessor stereo;
        NvNonlinearProcessor internal;
        NvSolverOptions options;
        options.search = NvSearch::balanced_armijo;
        constexpr auto initial = NvGain::shunt_120_ohms;
        require(stereo.prepare(rate, ChannelLayout::stereo, initial, options) == NvStatus::ok &&
                    internal.prepare(2 * rate, ChannelLayout::mono, initial, options) ==
                        NvStatus::ok,
                "prepare matching host and internal grids");
        std::array<double, count> signal{}, silence{}, left{}, right{};
        for (std::size_t n = 0; n < count; ++n) {
            signal[n] = 0.03 * std::sin(0.23 * static_cast<double>(n));
        }
        constexpr std::array events{NvGainEvent{0, NvGain::open}, NvGainEvent{113, initial},
                                    NvGainEvent{127, NvGain::shunt_330_ohms},
                                    NvGainEvent{128, initial}, NvGainEvent{400, NvGain::open}};
        require(stereo.process(std::array<Input, 2>{signal, silence},
                               std::array<Output, 2>{left, right}, events)
                            .status == NvStatus::ok &&
                    right == silence,
                "stereo independent state with gain changes");
        research::detail::Interpolator2x up;
        research::detail::Decimator2x down;
        std::array<double, 2 * count> high{};
        for (std::size_t n = 0; n < count; ++n) {
            const auto pair = up.push(signal[n]);
            high[2 * n] = pair[0];
            high[2 * n + 1] = pair[1];
        }
        constexpr std::array high_events{NvGainEvent{31, NvGain::open}, NvGainEvent{257, initial},
                                         NvGainEvent{285, NvGain::shunt_330_ohms},
                                         NvGainEvent{287, initial}};
        require(
            internal.process(std::array<Input, 1>{high}, std::array<Output, 1>{high}, high_events)
                    .status == NvStatus::ok,
            "internal event mapping render");
        for (std::size_t n = 0; n < count; ++n) {
            require(left[n] == down.push({high[2 * n], high[2 * n + 1]}),
                    "gain event must be delayed 31 internal ticks");
        }

        stereo.reset();
        auto split = signal;
        std::size_t start{}, event{};
        for (std::size_t length : {1U, 15U, 129U, 3U, 252U, 1U}) {
            std::array<NvGainEvent, events.size()> local{};
            std::size_t num{};
            while (event < events.size() && events[event].sample_offset < start + length) {
                local[num++] = {events[event].sample_offset - start, events[event].gain};
                ++event;
            }
            const auto block = std::span{split}.subspan(start, length);
            require(
                stereo.process(
                          std::array<Input, 2>{block, std::span{silence}.subspan(start, length)},
                          std::array<Output, 2>{block, std::span{right}.subspan(start, length)},
                          std::span{local}.first(num))
                        .status == NvStatus::ok,
                "arbitrary host blocks and in-place processing");
            start += length;
        }
        require(start == count && split == left && right == silence, "partition and reset parity");
    }
}

void guard_and_failure() {
    NvOversampledProcessor chain;
    constexpr auto gain = NvGain::shunt_120_ohms;
    require(chain.process({}, {}).status == NvStatus::not_prepared, "unprepared guard");
    require(chain.prepare(96000, ChannelLayout::mono, gain) == NvStatus::unsupported_rate,
            "unsupported host grid");
    NvSolverOptions options;
    options.max_iterations = 1;
    require(chain.prepare(48000, ChannelLayout::mono, gain, options) == NvStatus::ok,
            "bounded research prepare");
    std::array<double, 128> input{}, output{};
    require(chain.process(std::array<Input, 1>{input}, std::array<Output, 1>{output},
                          std::array{NvGainEvent{128, gain}})
                    .status == NvStatus::invalid_events,
            "reject bad events before advancing state");
    input[0] = std::numeric_limits<double>::quiet_NaN();
    const auto sanitized =
        chain.process(std::array<Input, 1>{input}, std::array<Output, 1>{output});
    require(sanitized.non_finite_inputs == 1 && sanitized.failed_steps == 0 &&
                std::all_of(output.begin(), output.end(), [](double x) { return x == 0; }),
            "sanitization before filter history");
    input[0] = 0.5;
    const auto failed = chain.process(std::array<Input, 1>{input}, std::array<Output, 1>{output});
    require(failed.status == NvStatus::recovered_samples && failed.failed_steps > 1 &&
                std::all_of(output.begin(), output.end(), [](double x) { return x == 0; }),
            "count failed internal ticks and filter the held output");
    input.fill(0);
    require(chain.process(std::array<Input, 1>{input}, std::array<Output, 1>{output}).status ==
                NvStatus::ok,
            "resume after interpolation tail and solver restart");
}

} // namespace

int main() {
    filter_response();
    partition_and_mapping();
    guard_and_failure();
}
