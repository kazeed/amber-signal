#ifndef AMBER_SIGNAL_NV_PROCESSING_DETAIL_HPP
#define AMBER_SIGNAL_NV_PROCESSING_DETAIL_HPP

#include "amber_signal/dsp/nv_processing.hpp"
#include "amber_signal/dsp/sample_rate.hpp"

#include <algorithm>
#include <array>
#include <functional>
#include <span>

namespace amber_signal::dsp::nv_detail {

constexpr std::size_t gain_index(NvGain gain) noexcept { return static_cast<std::size_t>(gain); }

inline bool overlaps(std::span<const double> a, std::span<const double> b) noexcept {
    const std::less<const double*> before;
    return !a.empty() && !b.empty() && before(a.data(), b.data() + b.size()) &&
           before(b.data(), a.data() + a.size());
}

inline bool valid_buffers(std::span<const std::span<const double>> input,
                          std::span<const std::span<double>> output, std::size_t frames) noexcept {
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

inline bool supported_rate(double rate) noexcept {
    constexpr std::array rates{44'100.0, 48'000.0, 88'200.0, 96'000.0};
    return is_valid_sample_rate(rate) && std::find(rates.begin(), rates.end(), rate) != rates.end();
}

inline bool valid_events(std::span<const NvGainEvent> events, std::size_t frames) noexcept {
    if (events.size() > frames) {
        return false;
    }
    for (std::size_t i = 0; i < events.size(); ++i) {
        if (events[i].sample_offset >= frames || gain_index(events[i].gain) >= 3 ||
            (i != 0 && events[i - 1].sample_offset >= events[i].sample_offset)) {
            return false;
        }
    }
    return true;
}

} // namespace amber_signal::dsp::nv_detail

#endif
