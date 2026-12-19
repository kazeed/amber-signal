#include "amber_signal/dsp/sample_rate.hpp"

#include <cmath>

namespace amber_signal::dsp {

bool is_valid_sample_rate(double sample_rate) noexcept {
    return std::isfinite(sample_rate) && sample_rate > 0.0;
}

} // namespace amber_signal::dsp
