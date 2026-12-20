#ifndef AMBER_SIGNAL_DSP_NV_PROCESSING_HPP
#define AMBER_SIGNAL_DSP_NV_PROCESSING_HPP

#include <cstddef>
#include <cstdint>

namespace amber_signal::dsp {

enum class ChannelLayout : std::uint8_t { mono = 1, stereo = 2 };
enum class NvGain : std::uint8_t { open, shunt_330_ohms, shunt_120_ohms };

struct NvGainEvent {
    std::size_t sample_offset;
    NvGain gain;
};

enum class NvStatus : std::uint8_t {
    ok,
    unsupported_rate,
    invalid_configuration,
    preparation_failed,
    not_prepared,
    invalid_buffers,
    invalid_events,
    recovered_samples,
};

struct NvProcessResult {
    NvStatus status;
    std::size_t non_finite_inputs{};
    std::size_t failed_steps{};
};

} // namespace amber_signal::dsp

#endif
