#ifndef AMBER_SIGNAL_DSP_NV_OVERSAMPLING_HPP
#define AMBER_SIGNAL_DSP_NV_OVERSAMPLING_HPP

#include "amber_signal/dsp/nv_nonlinear.hpp"

namespace amber_signal::dsp::research {

namespace detail {

using SamplePair = std::array<double, 2>;
inline constexpr std::size_t halfband_center = 31;

// Each stored even phase uses taps 0, 2, ..., 62 of the 63-tap half-band FIR.
// Its odd phase is the single center coefficient at tap 31.
class HalfbandHistory {
  public:
    void push(double sample) noexcept;
    [[nodiscard]] double even_phase() const noexcept;
    [[nodiscard]] double delayed(std::size_t age) const noexcept;

  private:
    std::array<double, 32> history_{};
    std::size_t newest_{};
};

class Interpolator2x {
  public:
    [[nodiscard]] SamplePair push(double sample) noexcept;

  private:
    HalfbandHistory input_;
};

class Decimator2x {
  public:
    [[nodiscard]] double push(SamplePair samples) noexcept;

  private:
    HalfbandHistory even_;
    HalfbandHistory odd_;
};

} // namespace detail

// Isolated NV feasibility experiment. Accepts 44.1 or 48 kHz host samples.
// Each host gain event reaches the circuit after the interpolation group delay.
class NvOversampledProcessor {
  public:
    using InputChannel = NvNonlinearProcessor::InputChannel;
    using OutputChannel = NvNonlinearProcessor::OutputChannel;
    static constexpr std::size_t interpolation_delay_ticks = detail::halfband_center;
    // Two equal FIR delays at 2x, expressed in host frames.
    static constexpr std::size_t latency_frames = detail::halfband_center;

    [[nodiscard]] NvStatus prepare(double host_rate, ChannelLayout layout, NvGain gain,
                                   const NvSolverOptions& options = {}) noexcept;
    void reset() noexcept;

    // failed_steps counts internal channel samples. Filter state advances even when
    // the circuit holds its state and output after a failed internal step.
    [[nodiscard]] NvProcessResult process(std::span<const InputChannel> input,
                                          std::span<const OutputChannel> output,
                                          std::span<const NvGainEvent> events = {}) noexcept;

  private:
    NvNonlinearProcessor circuit_;
    std::array<detail::Interpolator2x, 2> interpolation_{};
    std::array<detail::Decimator2x, 2> decimation_{};
    std::array<std::optional<NvGain>, (interpolation_delay_ticks + 1) / 2> gain_delay_{};
    std::size_t gain_position_{};
    std::size_t channels_{};
};

} // namespace amber_signal::dsp::research

#endif
