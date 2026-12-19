#include "amber_signal/dsp/sample_rate.hpp"

#include <array>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string_view>

int main() {
    struct Case {
        std::string_view description;
        double sample_rate;
        bool expected;
    };

    constexpr double infinity = std::numeric_limits<double>::infinity();
    constexpr double nan = std::numeric_limits<double>::quiet_NaN();

    constexpr std::array cases{
        Case{"44.1 kHz", 44'100.0, true},
        Case{"96 kHz", 96'000.0, true},
        Case{"zero", 0.0, false},
        Case{"negative zero", -0.0, false},
        Case{"negative rate", -48'000.0, false},
        Case{"positive infinity", infinity, false},
        Case{"negative infinity", -infinity, false},
        Case{"NaN", nan, false},
    };

    for (const auto& [description, sample_rate, expected] : cases) {
        if (amber_signal::dsp::is_valid_sample_rate(sample_rate) != expected) {
            std::cerr << "Unexpected result for " << description << '\n';
            return EXIT_FAILURE;
        }
    }

    return EXIT_SUCCESS;
}
