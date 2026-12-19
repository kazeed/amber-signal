#ifndef AMBER_SIGNAL_DSP_SAMPLE_RATE_HPP
#define AMBER_SIGNAL_DSP_SAMPLE_RATE_HPP

namespace amber_signal::dsp {

// Tests whether a rate in hertz is finite and strictly positive.
[[nodiscard]] bool is_valid_sample_rate(double sample_rate) noexcept;

} // namespace amber_signal::dsp

#endif
