#include "amber_signal/dsp/nv_nonlinear.hpp"

#include "nv_circuit.hpp"
#include "nv_processing_detail.hpp"
#include "nv_schur.hpp"

#if defined(AMBER_NV_DIAGNOSTICS)
#include "nv_diagnostics.hpp"
#endif

#include <cmath>

namespace amber_signal::dsp {

NvStatus NvNonlinearProcessor::prepare(double sample_rate, ChannelLayout layout, NvGain gain,
                                       const NvSolverOptions& options) noexcept {
    if (!nv_detail::supported_rate(sample_rate)) {
        return NvStatus::unsupported_rate;
    }
    if ((layout != ChannelLayout::mono && layout != ChannelLayout::stereo) ||
        nv_detail::gain_index(gain) >= 3 || !nv_detail::valid_options(options)) {
        return NvStatus::invalid_configuration;
    }
    nv_detail::Vector bias{};
    if (nv_detail::solve_bias(bias).status != NvStepStatus::converged) {
        return NvStatus::preparation_failed;
    }
    bias_ = nv_detail::device_bias(bias);
    options_ = options;
    rate_ = sample_rate;
    channels_ = static_cast<std::size_t>(layout);
    initial_gain_ = gain;
    reset();
    return NvStatus::ok;
}

void NvNonlinearProcessor::reset() noexcept {
    state_ = {};
    gain_ = initial_gain_;
    for (auto& channel : state_) {
        channel.accepted_gain = gain_;
    }
}

std::optional<double>
NvNonlinearProcessor::input_terminal_voltage(std::size_t channel) const noexcept {
    if (channel >= channels_) {
        return std::nullopt;
    }
    return state_[channel].voltage[nv_detail::u];
}

std::optional<NvStepReport> NvNonlinearProcessor::last_step(std::size_t channel) const noexcept {
    if (channel >= channels_) {
        return std::nullopt;
    }
    return state_[channel].report;
}

NvProcessResult NvNonlinearProcessor::process(std::span<const InputChannel> input,
                                              std::span<const OutputChannel> output,
                                              std::span<const NvGainEvent> events) noexcept {
#if defined(AMBER_NV_DIAGNOSTICS)
    nv_detail::diagnostics::Timer timer{nv_detail::diagnostics::process};
#endif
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
    std::size_t event{};
    std::optional<nv_detail::SchurWorkspace> workspace;
    if (options_.linear_solve == NvLinearSolve::passive_schur) {
        workspace.emplace();
    }
    for (std::size_t frame = 0; frame < frames; ++frame) {
        if (event < events.size() && events[event].sample_offset == frame) {
            gain_ = events[event++].gain;
        }
        for (std::size_t channel = 0; channel < channels_; ++channel) {
            double sample = input[channel][frame];
            if (!std::isfinite(sample)) {
                ++result.non_finite_inputs;
                sample = 0;
            }
            auto& accepted = state_[channel];
            if (nv_detail::advance_with_workspace(accepted, bias_, sample, gain_, rate_, options_,
                                                  {}, workspace ? &*workspace : nullptr)
                    .status != NvStepStatus::converged) {
                ++result.failed_steps;
            }
            output[channel][frame] = accepted.voltage[nv_detail::p];
        }
    }
    if (result.non_finite_inputs != 0 || result.failed_steps != 0) {
        result.status = NvStatus::recovered_samples;
    }
    return result;
}

} // namespace amber_signal::dsp
