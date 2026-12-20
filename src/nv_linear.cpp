#include "amber_signal/dsp/nv_linear.hpp"

#include "amber_signal/dsp/sample_rate.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <utility>

namespace amber_signal::dsp {
namespace {

struct Stamp {
    std::size_t row;
    std::size_t column;
    double value;
};

#include "nv_tangent.inc"

constexpr std::size_t gain_index(NvGain gain) noexcept { return static_cast<std::size_t>(gain); }

bool overlaps(std::span<const double> a, std::span<const double> b) noexcept {
    const std::less<const double*> before;
    return !a.empty() && !b.empty() && before(a.data(), b.data() + b.size()) &&
           before(b.data(), a.data() + a.size());
}

bool valid_buffers(std::span<const NvLinearProcessor::InputChannel> input,
                   std::span<const NvLinearProcessor::OutputChannel> output,
                   std::size_t frames) noexcept {
    for (std::size_t channel = 0; channel < input.size(); ++channel) {
        if (input[channel].size() != frames || output[channel].size() != frames) {
            return false;
        }
        if (input[channel].data() != output[channel].data() &&
            overlaps(input[channel], output[channel])) {
            return false;
        }
    }
    return input.size() == 1 || (!overlaps(input[0], input[1]) && !overlaps(output[0], output[1]) &&
                                 !overlaps(input[0], output[1]) && !overlaps(input[1], output[0]));
}

} // namespace

// Elimination with partial pivoting on row-equilibrated equations. The
// identity right-hand sides yield an explicit small, fixed-cost solve map.
bool NvLinearProcessor::inverse_map(Matrix matrix, Matrix& map) noexcept {
    for (std::size_t i = 0; i < node_count; ++i) {
        double scale{};
        for (const double value : matrix[i]) {
            scale = std::max(scale, std::abs(value));
        }
        if (!std::isfinite(scale) || scale == 0.0) {
            return false;
        }
        for (double& value : matrix[i]) {
            value /= scale;
        }
        map[i][i] = 1.0 / scale;
    }

    for (std::size_t column = 0; column < node_count; ++column) {
        std::size_t pivot = column;
        for (std::size_t row = column + 1; row < node_count; ++row) {
            if (std::abs(matrix[row][column]) > std::abs(matrix[pivot][column])) {
                pivot = row;
            }
        }
        const double diagonal = matrix[pivot][column];
        if (!std::isfinite(diagonal) ||
            std::abs(diagonal) <= std::numeric_limits<double>::epsilon() * node_count) {
            return false;
        }
        std::swap(matrix[pivot], matrix[column]);
        std::swap(map[pivot], map[column]);
        for (std::size_t row = column + 1; row < node_count; ++row) {
            const double factor = matrix[row][column] / diagonal;
            for (std::size_t j = column + 1; j < node_count; ++j) {
                matrix[row][j] -= factor * matrix[column][j];
            }
            for (std::size_t j = 0; j < node_count; ++j) {
                map[row][j] -= factor * map[column][j];
            }
        }
    }

    for (std::size_t i = node_count; i-- > 0;) {
        for (std::size_t j = 0; j < node_count; ++j) {
            for (std::size_t k = i + 1; k < node_count; ++k) {
                map[i][j] -= matrix[i][k] * map[k][j];
            }
            map[i][j] /= matrix[i][i];
            if (!std::isfinite(map[i][j])) {
                return false;
            }
        }
    }
    return true;
}

NvStatus NvLinearProcessor::prepare(double sample_rate, ChannelLayout layout,
                                    NvGain gain) noexcept {
    constexpr std::array supported_rates{44'100.0, 48'000.0, 88'200.0, 96'000.0};
    if (!is_valid_sample_rate(sample_rate) ||
        std::find(supported_rates.begin(), supported_rates.end(), sample_rate) ==
            supported_rates.end()) {
        return NvStatus::unsupported_rate;
    }
    if ((layout != ChannelLayout::mono && layout != ChannelLayout::stereo) ||
        gain_index(gain) >= maps_.size()) {
        return NvStatus::invalid_configuration;
    }

    decltype(maps_) prepared{};
    Matrix base{};
    for (const auto& stamp : conductance) {
        base[stamp.row][stamp.column] = stamp.value;
    }
    for (std::size_t index = 0; index < prepared.size(); ++index) {
        Matrix backward_euler = base;
        backward_euler[terminal_t][terminal_t] += shunt_conductances[index];
        Matrix trapezoidal = backward_euler;
        for (const auto& stamp : capacitance) {
            backward_euler[stamp.row][stamp.column] += sample_rate * stamp.value;
            trapezoidal[stamp.row][stamp.column] += 2.0 * sample_rate * stamp.value;
        }
        if (!inverse_map(backward_euler, prepared[index].backward_euler) ||
            !inverse_map(trapezoidal, prepared[index].trapezoidal)) {
            return NvStatus::preparation_failed;
        }
    }
    maps_ = prepared;
    rate_ = sample_rate;
    channels_ = static_cast<std::size_t>(layout);
    initial_gain_ = gain;
    reset();
    return NvStatus::ok;
}

void NvLinearProcessor::reset() noexcept {
    state_ = {};
    gain_ = initial_gain_;
}

std::optional<double>
NvLinearProcessor::input_terminal_voltage(std::size_t channel) const noexcept {
    if (channel >= channels_) {
        return std::nullopt;
    }
    return state_[channel].terminal_voltage;
}

// The charge rows in C5_B6 and S are dependent. Reconstruct them from the
// AS-11 null directions so roundoff cannot accumulate algebraic history.
void NvLinearProcessor::complete_charge_rows(Vector& values) noexcept {
    values[c5_b6] = 0.0;
    values[terminal_s] = -((values[e5] + values[qtr5_c]) + values[qtr5_b]);
}

bool NvLinearProcessor::step(Channel& channel, double input, bool switched,
                             double& output) const noexcept {
    const auto& maps = maps_[gain_index(gain_)];
    const auto& map = switched ? maps.backward_euler : maps.trapezoidal;
    Vector rhs = switched ? channel.scaled_charge : channel.history;
    rhs[terminal_u] += source_conductance * input;

    Vector voltage{};
    for (std::size_t i = 0; i < node_count; ++i) {
        for (std::size_t j = 0; j < node_count; ++j) {
            voltage[i] += map[i][j] * rhs[j];
        }
    }
    if (!std::all_of(voltage.begin(), voltage.end(),
                     [](double value) { return std::isfinite(value); })) {
        return false;
    }

    Channel next{};
    for (const auto& stamp : capacitance) {
        next.scaled_charge[stamp.row] += stamp.value * voltage[stamp.column];
    }
    for (std::size_t i = 0; i < node_count; ++i) {
        next.scaled_charge[i] *= rate_;
        next.history[i] = switched ? 3.0 * next.scaled_charge[i] - channel.scaled_charge[i]
                                   : 4.0 * next.scaled_charge[i] - channel.history[i];
    }
    complete_charge_rows(next.scaled_charge);
    complete_charge_rows(next.history);
    const auto finite = [](double value) { return std::isfinite(value); };
    if (!std::all_of(next.scaled_charge.begin(), next.scaled_charge.end(), finite) ||
        !std::all_of(next.history.begin(), next.history.end(), finite)) {
        return false;
    }
    next.terminal_voltage = voltage[terminal_u];
    channel = next;
    output = voltage[terminal_p];
    return true;
}

NvProcessResult NvLinearProcessor::process(std::span<const InputChannel> input,
                                           std::span<const OutputChannel> output,
                                           std::span<const NvGainEvent> events) noexcept {
    if (channels_ == 0) {
        return {NvStatus::not_prepared};
    }
    if (input.size() != channels_ || output.size() != channels_) {
        return {NvStatus::invalid_buffers};
    }
    const auto frames = input.front().size();
    if (!valid_buffers(input, output, frames)) {
        return {NvStatus::invalid_buffers};
    }
    if (events.size() > frames) {
        return {NvStatus::invalid_events};
    }
    for (std::size_t index = 0; index < events.size(); ++index) {
        if (events[index].sample_offset >= frames ||
            gain_index(events[index].gain) >= maps_.size() ||
            (index != 0 && events[index - 1].sample_offset >= events[index].sample_offset)) {
            return {NvStatus::invalid_events};
        }
    }

    NvProcessResult result{NvStatus::ok};
    std::size_t event{};
    for (std::size_t frame = 0; frame < frames; ++frame) {
        bool switched{};
        if (event < events.size() && events[event].sample_offset == frame) {
            switched = gain_ != events[event].gain;
            gain_ = events[event++].gain;
        }
        for (std::size_t channel = 0; channel < channels_; ++channel) {
            double sample = input[channel][frame];
            if (!std::isfinite(sample)) {
                ++result.non_finite_inputs;
                sample = 0.0;
            }
            if (!step(state_[channel], sample, switched, output[channel][frame])) {
                ++result.failed_steps;
                state_[channel] = {};
                output[channel][frame] = 0.0;
            }
        }
    }
    if (result.non_finite_inputs != 0 || result.failed_steps != 0) {
        result.status = NvStatus::recovered_samples;
    }
    return result;
}

} // namespace amber_signal::dsp
