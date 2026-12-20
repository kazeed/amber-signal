#include "amber_signal/dsp/nv_oversampling.hpp"

#include "nv_processing_detail.hpp"

#include <algorithm>
#include <cmath>

namespace amber_signal::dsp::research {
namespace {

constexpr std::array even_taps{
    -1.3682285878178981e-05, 7.3679693039267112e-05, -0.00021592026964457504,
    0.00049873619832222773,  -0.0010020207935613865, 0.0018300513548989146,
    -0.0031149856814198349,  0.005023280438437595,   -0.007769915287323393,
    0.011651123840920524,    -0.017121098677189587,  0.024981867601263325,
    -0.036911320448530772,   0.057271029750065663,   -0.10215334928790419,
    0.31697252385450436,
};
constexpr std::size_t chunk_size = 128;

} // namespace

void detail::HalfbandHistory::push(double sample) noexcept {
    newest_ = (newest_ + 1) % history_.size();
    history_[newest_] = sample;
}

double detail::HalfbandHistory::delayed(std::size_t age) const noexcept {
    return history_[(newest_ + history_.size() - age) % history_.size()];
}

double detail::HalfbandHistory::even_phase() const noexcept {
    double sum{};
    for (std::size_t i = 0; i < even_taps.size(); ++i) {
        sum += even_taps[i] * (delayed(i) + delayed(history_.size() - 1 - i));
    }
    return sum;
}

detail::SamplePair detail::Interpolator2x::push(double sample) noexcept {
    input_.push(sample);
    return {2 * input_.even_phase(), input_.delayed(halfband_center / 2)};
}

double detail::Decimator2x::push(SamplePair samples) noexcept {
    even_.push(samples[0]);
    odd_.push(samples[1]);
    return even_.even_phase() + 0.5 * odd_.delayed((halfband_center + 1) / 2);
}

NvStatus NvOversampledProcessor::prepare(double host_rate, ChannelLayout layout, NvGain gain,
                                         const NvSolverOptions& options) noexcept {
    if (host_rate != 44'100 && host_rate != 48'000) {
        return NvStatus::unsupported_rate;
    }
    const auto status = circuit_.prepare(2 * host_rate, layout, gain, options);
    if (status == NvStatus::ok) {
        channels_ = static_cast<std::size_t>(layout);
        reset();
    }
    return status;
}

void NvOversampledProcessor::reset() noexcept {
    circuit_.reset();
    interpolation_ = {};
    decimation_ = {};
    gain_delay_ = {};
    gain_position_ = 0;
}

NvProcessResult NvOversampledProcessor::process(std::span<const InputChannel> input,
                                                std::span<const OutputChannel> output,
                                                std::span<const NvGainEvent> events) noexcept {
    if (channels_ == 0) {
        return {NvStatus::not_prepared};
    }
    if (input.size() != channels_ || output.size() != channels_) {
        return {NvStatus::invalid_buffers};
    }
    const auto frames = input.front().size();
    if (!nv_detail::valid_buffers(input, output, frames)) {
        return {NvStatus::invalid_buffers};
    }
    if (!nv_detail::valid_events(events, frames)) {
        return {NvStatus::invalid_events};
    }

    NvProcessResult result{NvStatus::ok};
    std::array<std::array<double, 2 * chunk_size>, 2> high{};
    std::array<NvGainEvent, chunk_size> high_events{};
    std::size_t event{};
    for (std::size_t start = 0; start < frames;) {
        const auto count = std::min(frames - start, chunk_size);
        std::size_t event_count{};
        for (std::size_t n = 0; n < count; ++n) {
            if (event < events.size() && events[event].sample_offset == start + n) {
                gain_delay_[gain_position_] = events[event++].gain;
            }
            gain_position_ = (gain_position_ + 1) % gain_delay_.size();
            if (gain_delay_[gain_position_]) {
                high_events[event_count++] = {2 * n + 1, *gain_delay_[gain_position_]};
                gain_delay_[gain_position_].reset();
            }
            for (std::size_t ch = 0; ch < channels_; ++ch) {
                double sample = input[ch][start + n];
                if (!std::isfinite(sample)) {
                    ++result.non_finite_inputs;
                    sample = 0;
                }
                const auto pair = interpolation_[ch].push(sample);
                high[ch][2 * n] = pair[0];
                high[ch][2 * n + 1] = pair[1];
            }
        }

        // Separate channel planes, each processed in place by the original solver.
        const std::array out{std::span{high[0]}.first(2 * count),
                             std::span{high[1]}.first(2 * count)};
        const std::array<InputChannel, 2> in{out[0], out[1]};
        const auto step =
            circuit_.process(std::span{in}.first(channels_), std::span{out}.first(channels_),
                             std::span{high_events}.first(event_count));
        if (step.status != NvStatus::ok && step.status != NvStatus::recovered_samples) {
            result.status = step.status;
            return result;
        }
        result.non_finite_inputs += step.non_finite_inputs;
        result.failed_steps += step.failed_steps;
        for (std::size_t ch = 0; ch < channels_; ++ch) {
            for (std::size_t n = 0; n < count; ++n) {
                output[ch][start + n] =
                    decimation_[ch].push({high[ch][2 * n], high[ch][2 * n + 1]});
            }
        }
        start += count;
    }
    if (result.non_finite_inputs != 0 || result.failed_steps != 0) {
        result.status = NvStatus::recovered_samples;
    }
    return result;
}

} // namespace amber_signal::dsp::research
