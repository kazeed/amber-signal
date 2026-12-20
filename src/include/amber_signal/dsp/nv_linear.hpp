#ifndef AMBER_SIGNAL_DSP_NV_LINEAR_HPP
#define AMBER_SIGNAL_DSP_NV_LINEAR_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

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

// Isolated BA283/AV NV small-signal fixture. Input is generator G, output is
// loaded P, both in volts relative to V. Call from one owner thread at a time.
class NvLinearProcessor {
  public:
    using InputChannel = std::span<const double>;
    using OutputChannel = std::span<double>;

    // Supports exactly 44100, 48000, 88200 and 96000 Hz. Success resets state.
    // Failure leaves the previous configuration and state usable.
    [[nodiscard]] NvStatus prepare(double sample_rate, ChannelLayout layout, NvGain gain) noexcept;

    // Restore the prepared bias, zero-drive history and initial gain. Safe before prepare.
    void reset() noexcept;

    // Equal-length planar channels. Exact same-channel in-place is permitted.
    // Any other overlap is invalid. Invalid calls leave state and output untouched.
    // Events must be strictly increasing and within the block. Each applies
    // before its frame, to both channels, and persists into the next call.
    [[nodiscard]] NvProcessResult process(std::span<const InputChannel> input,
                                          std::span<const OutputChannel> output,
                                          std::span<const NvGainEvent> events = {}) noexcept;

    // Diagnostic U port after the last processed sample, relative to V.
    [[nodiscard]] std::optional<double> input_terminal_voltage(std::size_t channel) const noexcept;

  private:
    static constexpr std::size_t node_count = 18;
    using Vector = std::array<double, node_count>;
    using Matrix = std::array<Vector, node_count>;

    struct GainMaps {
        Matrix trapezoidal{};
        Matrix backward_euler{};
    };

    struct Channel {
        Vector scaled_charge{};
        Vector history{};
        double terminal_voltage{};
    };

    static bool inverse_map(Matrix matrix, Matrix& map) noexcept;
    static void complete_charge_rows(Vector& values) noexcept;
    bool step(Channel& channel, double input, bool switched, double& output) const noexcept;

    std::array<GainMaps, 3> maps_{};
    std::array<Channel, 2> state_{};
    double rate_{};
    std::size_t channels_{};
    NvGain initial_gain_{NvGain::open};
    NvGain gain_{NvGain::open};
};

} // namespace amber_signal::dsp

#endif
