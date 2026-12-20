#include "../src/nv_circuit.hpp"
#include "amber_signal/dsp/nv_linear.hpp"
#include "amber_signal/dsp/nv_nonlinear.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <numbers>
#include <string_view>

namespace {

using namespace amber_signal::dsp;
using nv_detail::Vector;

namespace frozen {

struct Stamp {
    std::size_t row;
    std::size_t column;
    double value;
};

#include "../src/nv_tangent.inc"

} // namespace frozen

constexpr std::array gains{NvGain::open, NvGain::shunt_330_ohms, NvGain::shunt_120_ohms};

void require(bool ok, std::string_view message) {
    if (!ok) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

template <typename Processor>
NvProcessResult mono(Processor& processor, std::span<const double> input, std::span<double> output,
                     std::span<const NvGainEvent> events = {}) {
    return processor.process(std::array{input}, std::array{output}, events);
}

void bias_and_derivatives() {
    Vector voltage{};
    const auto dc = nv_detail::solve_bias(voltage);
    require(dc.status == NvStepStatus::converged && dc.max_residual_a < 1e-12,
            "assembled DC residual");

    constexpr std::array expected{0.0,
                                  0.0,
                                  0.0,
                                  0.0,
                                  1.8265926650915296,
                                  3.1962559630550347,
                                  1.2089286260282,
                                  8.41592081060318,
                                  2.522446670581602,
                                  7.720363925956576,
                                  1.9201522907081496,
                                  10.130955584760201};
    for (std::size_t i = 0; i < expected.size(); ++i) {
        require(std::abs(voltage[i] - expected[i]) < 1e-6, "AS-09 board operating point");
    }
    require(std::abs(nv_detail::supply_current(voltage) - 0.004379918543567124) < 1e-9,
            "AS-09 supply current");

    nv_detail::Matrix conductance{}, capacitance{};
    for (const auto& stamp : frozen::conductance) {
        conductance[stamp.row][stamp.column] = stamp.value;
    }
    for (const auto& stamp : frozen::capacitance) {
        capacitance[stamp.row][stamp.column] = stamp.value;
    }
    for (std::size_t i = 0; i < gains.size(); ++i) {
        const auto assembled = nv_detail::linearize(voltage, gains[i]);
        for (std::size_t row = 0; row < voltage.size(); ++row) {
            require(std::abs(assembled.conduction[row]) < 1e-12, "DC invariant across shunts");
            for (std::size_t col = 0; col < voltage.size(); ++col) {
                const double gt = (row == nv_detail::t && col == nv_detail::t)
                                      ? frozen::shunt_conductances[i]
                                      : 0.0;
                // AS-14 froze finite-difference stamps at its looser bias solution.
                require(std::abs(assembled.conductance[row][col] - conductance[row][col] - gt) <
                            5e-8,
                        "conductance differs from frozen AS-13/14 tangent");
                require(std::abs(assembled.capacitance[row][col] - capacitance[row][col]) < 1e-15,
                        "charge derivative differs from frozen AS-13/14 tangent");
            }
        }
    }

    auto overloaded = voltage;
    overloaded[nv_detail::tr4_b] += 0.03;
    overloaded[nv_detail::tr4_c] = overloaded[nv_detail::tr4_b] - 0.61;
    overloaded[nv_detail::tr5_b] = overloaded[nv_detail::e5] - 0.3;
    for (const auto& point : {voltage, overloaded}) {
        const auto assembled = nv_detail::linearize(point, NvGain::shunt_120_ohms);
        constexpr double h = 2e-6;
        for (std::size_t col = 0; col < point.size(); ++col) {
            auto plus = point;
            auto minus = point;
            plus[col] += h;
            minus[col] -= h;
            const auto upper = nv_detail::linearize(plus, NvGain::shunt_120_ohms);
            const auto lower = nv_detail::linearize(minus, NvGain::shunt_120_ohms);
            for (std::size_t row = 0; row < point.size(); ++row) {
                const double derivative = (upper.conduction[row] - lower.conduction[row]) / (2 * h);
                const double charge = (upper.charge[row] - lower.charge[row]) / (2 * h);
                require(std::abs(derivative - assembled.conductance[row][col]) < 5e-9,
                        "assembled conduction finite difference");
                require(std::abs(charge - assembled.capacitance[row][col]) < 1e-13,
                        "assembled charge finite difference");
            }
        }
    }
}

void tangent_and_reset() {
    NvNonlinearProcessor nonlinear;
    NvLinearProcessor linear;
    std::array<double, 161> input{}, output{}, expected{}, repeat{};
    for (double rate : {44100.0, 48000.0, 88200.0, 96000.0}) {
        for (auto gain : gains) {
            require(nonlinear.prepare(rate, ChannelLayout::mono, gain) == NvStatus::ok &&
                        linear.prepare(rate, ChannelLayout::mono, gain) == NvStatus::ok,
                    "supported rates and gains");
            for (std::size_t i = 0; i < input.size(); ++i) {
                input[i] =
                    50e-6 * std::sin(2 * std::numbers::pi * 1000 * static_cast<double>(i) / rate);
            }
            require(mono(nonlinear, input, output).status == NvStatus::ok &&
                        mono(linear, input, expected).status == NvStatus::ok,
                    "linear-limit renders");
            for (std::size_t i = 0; i < input.size(); ++i) {
                require(std::abs(output[i] - expected[i]) < 3e-7, "approach to AS-14 tangent");
            }
            nonlinear.reset();
            require(mono(nonlinear, input, repeat).status == NvStatus::ok && output == repeat,
                    "reset reproduces same render");
        }
    }
    nonlinear.reset();
    input.fill(0);
    require(mono(nonlinear, input, output).status == NvStatus::ok && output == input &&
                nonlinear.input_terminal_voltage(0) == 0.0,
            "exact zero-deviation at bias");
}

void overload_regions() {
    Vector bias{};
    require(nv_detail::solve_bias(bias).status == NvStepStatus::converged, "bias for overload");
    for (auto method : {NvIntegration::backward_euler, NvIntegration::trapezoidal}) {
        NvSolverOptions options;
        options.integration = method;
        const auto device_bias = nv_detail::device_bias(bias);
        nv_detail::NvState state;
        state.accepted_gain = NvGain::shunt_120_ohms;
        double negative_peak{}, positive_peak{};
        bool tr4_saturated{}, tr5_saturated{}, tr5_reverse_be{};
        for (std::size_t sample = 0; sample < 768; ++sample) {
            const double level = 0.5 * std::min(1.0, static_cast<double>(sample) / 96.0);
            const double input =
                level * std::sin(2 * std::numbers::pi * static_cast<double>(sample) / 96.0);
            const auto report = nv_detail::advance(state, device_bias, input,
                                                   NvGain::shunt_120_ohms, 96000, options);
            require(report.status == NvStepStatus::converged && report.scaled_residual <= 1,
                    "matched-step overload convergence");
            const auto voltage = [&state, &bias](nv_detail::Node n) {
                return bias[n] + state.voltage[n];
            };
            tr4_saturated |= voltage(nv_detail::tr4_b) > voltage(nv_detail::e4) &&
                             voltage(nv_detail::tr4_b) > voltage(nv_detail::tr4_c);
            tr5_saturated |= voltage(nv_detail::tr5_b) > voltage(nv_detail::e5) &&
                             voltage(nv_detail::tr5_b) > voltage(nv_detail::tr5_c);
            tr5_reverse_be |= voltage(nv_detail::tr5_b) < voltage(nv_detail::e5);
            negative_peak = std::min(negative_peak, state.voltage[nv_detail::p]);
            positive_peak = std::max(positive_peak, state.voltage[nv_detail::p]);
        }
        // Coarse regression bounds around the observed clipped branch solution,
        // keeping performance/recovery budgets separate from this test.
        require(tr4_saturated && tr5_saturated && tr5_reverse_be && negative_peak > -5.7 &&
                    negative_peak < -5.0 && positive_peak > 6.0 && positive_peak < 6.8,
                "coupled clipping regions and asymmetric peaks");
    }
}

void partition_and_failure(NvSearch search = NvSearch::weighted_max,
                           NvLinearSolve linear = NvLinearSolve::dense) {
    NvNonlinearProcessor processor;
    require(mono(processor, {}, {}).status == NvStatus::not_prepared, "unprepared process");
    require(processor.prepare(192000, ChannelLayout::stereo, NvGain::open) ==
                NvStatus::unsupported_rate,
            "diagnostic rates are not exposed by the public processor");
    auto options = NvSolverOptions{};
    options.search = search;
    options.linear_solve = linear;
    options.max_iterations = 33;
    require(processor.prepare(96000, ChannelLayout::mono, NvGain::open, options) ==
                NvStatus::invalid_configuration,
            "hard solver limit");
    options.max_iterations = NvSolverOptions{}.max_iterations;
    require(processor.prepare(96000, ChannelLayout::stereo, NvGain::open, options) == NvStatus::ok,
            "stereo prepare");
    std::array<double, 96> signal{};
    for (std::size_t i = 0; i < signal.size(); ++i) {
        signal[i] = 0.01 * std::sin(0.2 * static_cast<double>(i));
    }
    const decltype(signal) silence{};
    std::array<double, signal.size()> whole{}, silent_output{};
    constexpr std::array events{NvGainEvent{23, NvGain::shunt_120_ohms},
                                NvGainEvent{55, NvGain::shunt_330_ohms},
                                NvGainEvent{72, NvGain::open}};
    using In = NvNonlinearProcessor::InputChannel;
    using Out = NvNonlinearProcessor::OutputChannel;
    require(processor.process(std::array<In, 2>{signal, silence},
                              std::array<Out, 2>{whole, silent_output}, events)
                        .status == NvStatus::ok &&
                silent_output == silence,
            "whole stereo isolation during loaded switches");
    processor.reset();
    auto split = signal;
    for (std::size_t frame = 0; frame < split.size(); ++frame) {
        const std::span sample{&split[frame], 1};
        const auto event = std::find_if(events.begin(), events.end(), [frame](const auto& e) {
            return e.sample_offset == frame;
        });
        const NvGainEvent rebased{0, event == events.end() ? NvGain::open : event->gain};
        const std::span<const NvGainEvent> local =
            event == events.end() ? std::span<const NvGainEvent>{} : std::span{&rebased, 1};
        require(processor
                        .process(std::array<In, 2>{sample, In{&silence[frame], 1}},
                                 std::array<Out, 2>{sample, Out{&silent_output[frame], 1}}, local)
                        .status == NvStatus::ok,
                "partitioned in-place stereo");
    }
    require(split == whole && silent_output == silence, "partition invariance");

    options.max_iterations = 1;
    require(processor.prepare(96000, ChannelLayout::mono, NvGain::open, options) == NvStatus::ok,
            "limited preparation uses independent DC settings");
    const std::array input{0.5, 0.0};
    std::array<double, 2> output{};
    auto result = mono(processor, std::span{input}.first(1), std::span{output}.first(1));
    require(result.failed_steps == 1 && result.status == NvStatus::recovered_samples &&
                processor.last_step(0)->status == NvStepStatus::iteration_limit &&
                processor.last_step(0)->solves == 1 && processor.input_terminal_voltage(0) == 0.0,
            "bounded failure leaves previous voltage and reports reason");
    require(mono(processor, std::span{input}.last(1), std::span{output}.last(1)).status ==
                    NvStatus::ok &&
                output == std::array{0.0, 0.0},
            "failure recovery uses accepted bias");

    Vector bias{};
    require(nv_detail::solve_bias(bias).status == NvStepStatus::converged, "bias for state check");
    const auto device_bias = nv_detail::device_bias(bias);
    nv_detail::NvState accepted;
    NvSolverOptions defaults{};
    defaults.search = search;
    require(nv_detail::advance(accepted, device_bias, 0.01, NvGain::open, 96000, defaults).status ==
                NvStepStatus::converged,
            "initial nonzero history");
    const auto before = accepted;
    require(nv_detail::advance(accepted, device_bias, 0.5, NvGain::shunt_120_ohms, 96000, options)
                        .status == NvStepStatus::iteration_limit &&
                accepted.voltage == before.voltage && accepted.charge == before.charge &&
                accepted.charge_current == before.charge_current &&
                accepted.accepted_gain == before.accepted_gain && accepted.restart,
            "failed switch committed electrical history");
    for (unsigned attempt = 0; attempt < 32; ++attempt) {
        const auto report =
            nv_detail::advance(accepted, device_bias, std::numeric_limits<double>::max(),
                               NvGain::shunt_120_ohms, 96000, defaults);
        require(report.status != NvStepStatus::converged &&
                    report.solves <= defaults.max_iterations &&
                    report.backtracks <= defaults.max_iterations * defaults.max_backtracks &&
                    accepted.voltage == before.voltage && accepted.charge == before.charge &&
                    accepted.charge_current == before.charge_current &&
                    accepted.accepted_gain == before.accepted_gain && accepted.restart,
                "sustained failed step changed accepted history");
    }
    auto be = defaults;
    be.integration = NvIntegration::backward_euler;
    auto expected = before;
    require(
        nv_detail::advance(expected, device_bias, 0.02, NvGain::shunt_120_ohms, 96000, be).status ==
                NvStepStatus::converged &&
            nv_detail::advance(accepted, device_bias, 0.02, NvGain::shunt_120_ohms, 96000, defaults)
                    .status == NvStepStatus::converged &&
            accepted.voltage == expected.voltage && accepted.charge == expected.charge,
        "switch/restart does not use accepted charge in backward Euler");

    const std::array invalid{std::numeric_limits<double>::quiet_NaN(), 0.0};
    require(mono(processor, invalid, output).non_finite_inputs == 1 && output[0] == 0,
            "nonfinite sample substituted and counted");
}

void corrected_burst_searches() {
    Vector voltage{};
    require(nv_detail::solve_bias(voltage).status == NvStepStatus::converged, "burst DC bias");
    const auto bias = nv_detail::device_bias(voltage);
    constexpr double rate = 48000;
    constexpr auto gain = NvGain::shunt_120_ohms;
    for (auto search : {NvSearch::absolute_energy, NvSearch::balanced_armijo}) {
        NvSolverOptions options{};
        options.search = search;
        nv_detail::NvState state{};
        state.accepted_gain = gain;
        for (std::size_t frame = 0; frame < 19200; ++frame) {
            const double time = static_cast<double>(frame) / rate;
            const double envelope =
                std::clamp(std::min((time - 0.050) * 1000, (0.151 - time) * 1000), 0.0, 1.0);
            const double drive =
                (0.0001 + envelope * (0.5 - 0.0001)) * std::sin(2 * std::numbers::pi * 1000 * time);
            const auto prior = state;
            const auto report = nv_detail::advance(state, bias, drive, gain, rate, options);
            require(report.status == NvStepStatus::converged &&
                        report.solves <= options.max_iterations &&
                        report.backtracks <= options.max_iterations * options.max_backtracks,
                    "opt-in search failed the complete nominal 48 kHz corrected burst");
            const auto audit =
                nv_detail::audit_step(prior, state, bias, drive, gain, rate, options);
            require(audit.history_matches && audit.scaled_kcl <= 1 && audit.scaled_correction <= 1,
                    "opt-in search committed a state outside the original step contract");
        }
    }
}

} // namespace

int main() {
    bias_and_derivatives();
    tangent_and_reset();
    overload_regions();
    partition_and_failure();
    partition_and_failure(NvSearch::absolute_energy);
    partition_and_failure(NvSearch::balanced_armijo);
    for (auto search :
         {NvSearch::weighted_max, NvSearch::absolute_energy, NvSearch::balanced_armijo}) {
        partition_and_failure(search, NvLinearSolve::exact_zero);
        partition_and_failure(search, NvLinearSolve::passive_schur);
    }
    corrected_burst_searches();
}
