#include "amber_signal/dsp/nv_linear.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <new>
#include <span>
#include <string_view>

namespace {

bool count_allocations{};
std::size_t allocations{};

} // namespace

// Observe ordinary C++ allocations during calls to the processor. Tests are single-threaded.
void* operator new(std::size_t bytes) {
    if (count_allocations) {
        ++allocations;
    }
    if (void* allocation = std::malloc(bytes == 0 ? 1 : bytes)) {
        return allocation;
    }
    throw std::bad_alloc{};
}

void* operator new[](std::size_t bytes) { return ::operator new(bytes); }

void operator delete(void* pointer) noexcept { std::free(pointer); }

void operator delete[](void* pointer) noexcept { ::operator delete(pointer); }

void operator delete(void* pointer, std::size_t) noexcept { ::operator delete(pointer); }

void operator delete[](void* pointer, std::size_t) noexcept { ::operator delete(pointer); }

namespace {

using amber_signal::dsp::ChannelLayout;
using amber_signal::dsp::NvGain;
using amber_signal::dsp::NvGainEvent;
using amber_signal::dsp::NvLinearProcessor;
using amber_signal::dsp::NvProcessResult;
using amber_signal::dsp::NvStatus;
using Input = NvLinearProcessor::InputChannel;
using Output = NvLinearProcessor::OutputChannel;

void require(bool ok, std::string_view message) {
    if (!ok) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

NvProcessResult mono(NvLinearProcessor& processor, Input input, Output output,
                     std::span<const NvGainEvent> events = {}) {
    count_allocations = true;
    const auto result = processor.process(std::array{input}, std::array{output}, events);
    count_allocations = false;
    return result;
}

void preparation_and_silence() {
    NvLinearProcessor processor;
    processor.reset();
    require(mono(processor, {}, {}).status == NvStatus::not_prepared, "unprepared process");
    require(!processor.input_terminal_voltage(0), "unprepared port");
    constexpr auto inf = std::numeric_limits<double>::infinity();
    constexpr auto nan = std::numeric_limits<double>::quiet_NaN();
    for (double rate : {0.0, -48'000.0, inf, nan, 192'000.0, 48'000.001}) {
        require(processor.prepare(rate, ChannelLayout::mono, NvGain::open) ==
                    NvStatus::unsupported_rate,
                "invalid or unsupported rate");
    }
    require(processor.prepare(48'000.0, static_cast<ChannelLayout>(0), NvGain::open) ==
                NvStatus::invalid_configuration,
            "invalid layout");
    require(processor.prepare(48'000.0, ChannelLayout::mono, static_cast<NvGain>(3)) ==
                NvStatus::invalid_configuration,
            "invalid prepared gain");
    for (double rate : {44'100.0, 48'000.0, 88'200.0, 96'000.0}) {
        for (auto gain : {NvGain::open, NvGain::shunt_330_ohms, NvGain::shunt_120_ohms}) {
            require(processor.prepare(rate, ChannelLayout::mono, gain) == NvStatus::ok,
                    "supported rate and gain");
            require(processor.input_terminal_voltage(0) == 0.0 &&
                        !processor.input_terminal_voltage(1),
                    "prepared U bias");
            require(mono(processor, {}, {}).status == NvStatus::ok, "zero frames");
            const std::array<double, 127> zero{};
            std::array<double, zero.size()> output{};
            output.fill(1.0);
            require(mono(processor, zero, output).status == NvStatus::ok && output == zero,
                    "P deviation at bias must be exactly zero");
        }
    }
}

void partition_reset_and_gain() {
    NvLinearProcessor processor;
    constexpr double rate = 48'000;
    constexpr std::array events{
        NvGainEvent{0, NvGain::shunt_330_ohms}, NvGainEvent{17, NvGain::shunt_120_ohms},
        NvGainEvent{18, NvGain::shunt_120_ohms}, NvGainEvent{41, NvGain::open}};
    std::array<double, 53> input{};
    for (std::size_t i = 0; i < input.size(); ++i) {
        input[i] = 50e-6 * std::cos(static_cast<double>(i) * 0.2);
    }
    std::array<double, input.size()> whole{};
    require(processor.prepare(rate, ChannelLayout::mono, NvGain::open) == NvStatus::ok,
            "prepare partition case");
    require(mono(processor, input, whole, events).status == NvStatus::ok, "whole render");
    const auto whole_u = processor.input_terminal_voltage(0);

    processor.reset();
    auto parts = input;
    constexpr std::array<std::size_t, 6> boundaries{0, 1, 17, 18, 41, input.size()};
    for (std::size_t i = 1; i < boundaries.size(); ++i) {
        const auto first = boundaries[i - 1];
        const auto count = boundaries[i] - first;
        std::array<NvGainEvent, events.size()> local{};
        std::size_t used{};
        for (auto event : events) {
            if (event.sample_offset >= first && event.sample_offset < first + count) {
                event.sample_offset -= first;
                local[used++] = event;
            }
        }
        auto block = std::span{parts}.subspan(first, count);
        require(mono(processor, block, block, std::span{local}.first(used)).status == NvStatus::ok,
                "split in-place render");
    }
    require(parts == whole && processor.input_terminal_voltage(0) == whole_u,
            "partition or in-place changed samples");

    processor.reset();
    std::array<double, input.size()> no_events{};
    require(mono(processor, input, no_events).status == NvStatus::ok && no_events != whole,
            "gain events must change the render");

    processor.reset();
    constexpr std::array delayed{NvGainEvent{17, NvGain::shunt_120_ohms}};
    require(mono(processor, input, parts, delayed).status == NvStatus::ok &&
                std::equal(parts.begin(), parts.begin() + 17, no_events.begin()) &&
                parts[17] != no_events[17],
            "event applies before its own frame");

    processor.reset();
    constexpr std::array same_gain{NvGainEvent{0, NvGain::open}};
    require(mono(processor, input, parts, same_gain).status == NvStatus::ok && parts == no_events,
            "same-gain event must not change integration");
    require(processor.prepare(44'100, ChannelLayout::mono, NvGain::open) == NvStatus::ok &&
                processor.input_terminal_voltage(0) == 0.0,
            "rate change resets state");
    require(processor.prepare(rate, ChannelLayout::mono, NvGain::open) == NvStatus::ok &&
                mono(processor, input, parts).status == NvStatus::ok && parts == no_events,
            "reprepare at original rate reproduces first render");
}

void stereo_and_buffer_errors() {
    NvLinearProcessor stereo;
    NvLinearProcessor reference;
    require(stereo.prepare(48'000, ChannelLayout::stereo, NvGain::shunt_120_ohms) == NvStatus::ok &&
                reference.prepare(48'000, ChannelLayout::mono, NvGain::shunt_120_ohms) ==
                    NvStatus::ok,
            "prepare stereo and mono comparison");
    std::array<double, 27> left{};
    left.front() = 50e-6;
    const decltype(left) right{};
    decltype(left) right_output{};
    decltype(left) expected{};
    require(mono(reference, left, expected).status == NvStatus::ok, "mono reference");

    count_allocations = true;
    const auto result = stereo.process(std::array<Input, 2>{left, right},
                                       std::array<Output, 2>{left, right_output});
    count_allocations = false;
    require(result.status == NvStatus::ok && left == expected && right_output == right &&
                stereo.input_terminal_voltage(1) == 0.0,
            "stereo in-place isolation");
    const auto last_u = stereo.input_terminal_voltage(0);
    require(stereo.prepare(0, ChannelLayout::stereo, NvGain::open) == NvStatus::unsupported_rate &&
                stereo.input_terminal_voltage(0) == last_u,
            "failed prepare preserves active state");

    require(
        stereo.process(std::array<Input, 2>{left, left}, std::array<Output, 2>{left, right_output})
                .status == NvStatus::invalid_buffers,
        "cross-channel input overlap");
    require(
        stereo.process(std::array<Input, 2>{left, right}, std::array<Output, 2>{right_output, left})
                .status == NvStatus::invalid_buffers,
        "cross-channel input/output overlap");
    require(stereo.process(std::array<Input, 2>{left, right},
                           std::array<Output, 2>{right_output, right_output})
                    .status == NvStatus::invalid_buffers,
            "cross-channel output overlap");
    require(mono(stereo, left, right_output).status == NvStatus::invalid_buffers,
            "layout mismatch");
    std::array<double, 4> aliased{1, 2, 3, 4};
    require(mono(reference, std::span{aliased}.first(3), std::span{aliased}.last(3)).status ==
                    NvStatus::invalid_buffers &&
                aliased == std::array{1.0, 2.0, 3.0, 4.0},
            "partial alias rejection");
    require(mono(reference, left, std::span{right_output}.first(1)).status ==
                NvStatus::invalid_buffers,
            "frame count mismatch");
    require(left == expected && right_output == right && stereo.input_terminal_voltage(0) == last_u,
            "invalid call modified the buffer or accepted state");

    stereo.reset();
    decltype(left) matching_input = expected;
    decltype(left) other_input = matching_input;
    const auto matching = stereo.process(std::array<Input, 2>{matching_input, other_input},
                                         std::array<Output, 2>{left, right_output});
    require(matching.status == NvStatus::ok && left == right_output, "identical stereo renders");
}

void invalid_events_and_samples() {
    NvLinearProcessor processor;
    require(processor.prepare(48'000, ChannelLayout::mono, NvGain::open) == NvStatus::ok,
            "prepare rejection cases");
    const std::array input{50e-6, -50e-6};
    std::array output{1.0, 1.0};
    for (const auto& events :
         {std::array{NvGainEvent{0, NvGain::open}, NvGainEvent{0, NvGain::open}},
          std::array{NvGainEvent{1, NvGain::open}, NvGainEvent{0, NvGain::open}},
          std::array{NvGainEvent{0, NvGain::open}, NvGainEvent{2, NvGain::open}},
          std::array{NvGainEvent{0, NvGain::open}, NvGainEvent{1, static_cast<NvGain>(3)}}}) {
        require(mono(processor, input, output, events).status == NvStatus::invalid_events &&
                    output == std::array{1.0, 1.0} && processor.input_terminal_voltage(0) == 0.0,
                "invalid event changed state or output");
    }
    const std::array event{NvGainEvent{0, NvGain::open}};
    require(mono(processor, {}, {}, event).status == NvStatus::invalid_events,
            "zero-frame event refused");
    constexpr auto nan = std::numeric_limits<double>::quiet_NaN();
    constexpr auto inf = std::numeric_limits<double>::infinity();
    const std::array invalid{nan, inf, -inf, 50e-6};
    std::array repaired{0.0, 0.0, 0.0, 50e-6};
    std::array finite_output{0.0, 0.0, 0.0, 0.0};
    const auto status = mono(processor, invalid, finite_output);
    require(status.status == NvStatus::recovered_samples && status.non_finite_inputs == 3 &&
                status.failed_steps == 0,
            "nonfinite inputs reported");
    processor.reset();
    require(mono(processor, repaired, repaired).status == NvStatus::ok && finite_output == repaired,
            "repaired inputs match zero substitution");

    processor.reset();
    constexpr auto max = std::numeric_limits<double>::max();
    const std::array large{max, 0.0};
    const auto overflow = mono(processor, large, output);
    require(overflow.status == NvStatus::recovered_samples && overflow.failed_steps == 1 &&
                overflow.non_finite_inputs == 0 && output == std::array{0.0, 0.0},
            "arithmetic failure must reset only its channel and report recovery");

    processor.reset();
    std::array<double, 2> expected{};
    require(mono(processor, input, expected).status == NvStatus::ok,
            "prepare isolated healthy-channel reference");
    require(processor.prepare(48'000, ChannelLayout::stereo, NvGain::open) == NvStatus::ok,
            "prepare stereo failure test");
    std::array<double, 2> healthy_output{};
    count_allocations = true;
    const auto stereo = processor.process(std::array<Input, 2>{large, input},
                                          std::array<Output, 2>{output, healthy_output});
    count_allocations = false;
    require(stereo.status == NvStatus::recovered_samples && stereo.failed_steps == 1 &&
                healthy_output == expected && output == std::array{0.0, 0.0},
            "failure in one channel changed the healthy channel");
}

} // namespace

int main() {
    preparation_and_silence();
    partition_reset_and_gain();
    stereo_and_buffer_errors();
    invalid_events_and_samples();
    require(allocations == 0, "C++ allocation observed during processing");
}
