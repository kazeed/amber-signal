#include "nv_circuit.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <numbers>
#include <string_view>

#if defined(__linux__) && defined(__x86_64__)
#include <xmmintrin.h>
#endif

namespace {

using namespace amber_signal::dsp;
using namespace amber_signal::dsp::nv_detail;

template <typename Range> void print(std::string_view label, const Range& values) {
    std::cout << label;
    for (double value : values) {
        std::cout << ',' << value;
    }
    std::cout << '\n';
}

bool equations() {
    Vector voltage{};
    if (solve_bias(voltage).status != NvStepStatus::converged) {
        return false;
    }
    print("DC", voltage);
    std::cout << "rail," << supply_current(voltage) << '\n';
    for (auto gain : {NvGain::open, NvGain::shunt_330_ohms, NvGain::shunt_120_ohms}) {
        auto overload = voltage;
        overload[tr4_b] += 0.03;
        overload[tr4_c] = overload[tr4_b] - 0.61;
        overload[tr5_b] = overload[e5] - 0.3;
        for (const auto& point : {voltage, overload}) {
            const auto eq = linearize(point, gain);
            print("conduction", eq.conduction);
            print("charge", eq.charge);
            for (const auto& row : eq.conductance) {
                print("G", row);
            }
            for (const auto& row : eq.capacitance) {
                print("C", row);
            }
        }
    }
    return true;
}

#if defined(__linux__) && defined(__x86_64__)

class MxcsrScope {
  public:
    MxcsrScope(unsigned mask, unsigned mode) : saved_(_mm_getcsr()) {
        _mm_setcsr((saved_ & ~mask) | mode);
    }

    ~MxcsrScope() { _mm_setcsr(saved_); }

    MxcsrScope(const MxcsrScope&) = delete;
    MxcsrScope& operator=(const MxcsrScope&) = delete;

  private:
    unsigned saved_;
};

std::int64_t cpu_ns() {
    timespec stamp{};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &stamp) != 0) {
        std::exit(EXIT_FAILURE);
    }
    return stamp.tv_sec * INT64_C(1000000000) + stamp.tv_nsec;
}

void kernels() {
    // Scalar normal operands, separate from the circuit and subnormal experiments.
    // The accumulator keeps every result observable and supplies the same loop
    // dependency in the load-only control.
    std::array<double, 4096> input{};
    for (std::size_t i = 0; i < input.size(); ++i) {
        input[i] = 0.5 + static_cast<double>(i) / input.size();
    }
    const auto measure = [&input](std::string_view name, auto operation) {
        constexpr std::size_t repeats = 512;
        double sum{};
        const auto start = cpu_ns();
        for (std::size_t i = 0; i < repeats; ++i) {
            for (double value : input) {
                sum += operation(value);
            }
        }
        const auto elapsed = cpu_ns() - start;
        std::cout << name << ',' << static_cast<double>(elapsed) / (input.size() * repeats) << ','
                  << sum << '\n';
    };
    std::cout << "kernel,cpu_ns_per_value,sum\n";
    measure("load", [](double x) { return x; });
    measure("division", [](double x) { return 1.0 / x; });
    measure("sqrt", [](double x) { return std::sqrt(x); });
    measure("exp", [](double x) { return std::exp(40 * x - 20); });
    measure("expm1", [](double x) { return std::expm1(40 * x - 20); });
    measure("log1p", [](double x) { return std::log1p(-0.5 * x); });
}

bool denormals() {
    constexpr double rate = 96000;
    constexpr std::size_t frames = 9600;
    constexpr unsigned daz = 1U << 6, ftz = 1U << 15;
    std::array<double, frames> input{}, output{};
    const std::array<NvNonlinearProcessor::InputChannel, 1> in{input};
    const std::array<NvNonlinearProcessor::OutputChannel, 1> out{output};

    std::cout << "mxcsr_mask,peak_v,input_subnormals,cpu_p50_ns_per_sample,failed,solves,peak_p\n";
    for (const double peak : {0.0, 1e-20, 1e-308}) {
        std::size_t subnormal{};
        {
            const MxcsrScope gradual{daz | ftz, 0};
            for (std::size_t i = 0; i < frames; ++i) {
                input[i] =
                    peak * std::sin(2 * std::numbers::pi * 1000 * (static_cast<double>(i) / rate));
                subnormal += (std::fpclassify(input[i]) == FP_SUBNORMAL);
            }
        }
        for (const unsigned mode : {0U, ftz, daz, ftz | daz}) {
            // Fixed input bits across modes. Set the mode on this standalone thread
            // outside processing, and restore it before doing any reporting.
            NvNonlinearProcessor processor;
            if (processor.prepare(rate, ChannelLayout::mono, NvGain::shunt_120_ohms) !=
                NvStatus::ok) {
                return false;
            }
            std::array<std::int64_t, 9> elapsed{};
            std::size_t failed{}, solves{};
            double peak_out{};
            {
                const MxcsrScope scope{daz | ftz, mode};
                for (auto& trial : elapsed) {
                    processor.reset();
                    const auto begin = cpu_ns();
                    const auto result = processor.process(in, out);
                    trial = cpu_ns() - begin;
                    failed += result.failed_steps;
                    if (result.non_finite_inputs != 0 || result.status != NvStatus::ok) {
                        return false;
                    }
                }
                processor.reset();
                for (const auto& sample : input) {
                    double p{};
                    const std::array<NvNonlinearProcessor::InputChannel, 1> single_in{
                        std::span{&sample, 1}};
                    const std::array<NvNonlinearProcessor::OutputChannel, 1> single_out{
                        std::span{&p, 1}};
                    const auto result = processor.process(single_in, single_out);
                    if (result.status != NvStatus::ok) {
                        return false;
                    }
                    solves += processor.last_step(0)->solves;
                    peak_out = std::max(peak_out, std::abs(p));
                }
            }
            std::sort(elapsed.begin(), elapsed.end());
            std::cout << mode << ',' << peak << ',' << subnormal << ','
                      << static_cast<double>(elapsed[elapsed.size() / 2]) / frames << ',' << failed
                      << ',' << solves << ',' << peak_out << '\n';
        }
    }
    return true;
}
#endif

} // namespace

int main(int argc, char** argv) {
    std::cout << std::setprecision(17);
    const std::string_view command = argc == 2 ? argv[1] : "";
    if (command == "equations") {
        return equations() ? EXIT_SUCCESS : EXIT_FAILURE;
    }
#if defined(__linux__) && defined(__x86_64__)
    if (command == "kernels") {
        kernels();
        return EXIT_SUCCESS;
    }
    if (command == "denormals") {
        return denormals() ? EXIT_SUCCESS : EXIT_FAILURE;
    }
#endif
    std::cerr
        << "usage: nv_solver_checks equations | denormals | kernels (timing on Linux x86-64)\n";
    return EXIT_FAILURE;
}
