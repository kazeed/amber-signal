#ifndef AMBER_SIGNAL_VST3_FAILURE_DIAGNOSTICS_HPP
#define AMBER_SIGNAL_VST3_FAILURE_DIAGNOSTICS_HPP

#include "amber_signal/dsp/nv_nonlinear.hpp"
#include "pluginterfaces/vst/ivstaudioprocessor.h"

#include <atomic>
#include <cstdint>
#include <type_traits>

namespace amber_signal::vst3 {

#if defined(AMBER_VST3_HOST_DIAGNOSTICS)
inline constexpr bool host_diagnostics_enabled = true;
#else
inline constexpr bool host_diagnostics_enabled = false;
#endif

// Stable adapter reason codes, independent of platform-specific SDK tresult values.
enum class FailureReason : std::uint32_t {
    none = 0,
    not_configured = 1,
    not_active = 2,
    not_processing = 3,
    negative_frames = 4,
    block_limit = 5,
    sample_format = 6,
    bus_count = 7,
    bus_storage = 8,
    channel_count = 9,
    channel_arrays = 10,
    channel_plane = 11,
    mode_mismatch = 12,
    unknown_mode = 13,
    automation_queues = 14,
    automation_storage = 15,
    automation_duplicate = 16,
    automation_points = 17,
    automation_read = 18,
    automation_offset = 19,
    automation_value = 20,
    nonfinite_input = 21,
    dsp_api = 22,
    dsp_model_domain = 23,
    dsp_singular = 24,
    dsp_no_descent = 25,
    dsp_iteration_limit = 26,
    dsp_nonfinite_input = 27,
    nonfinite_output = 28,
    output_range = 29,
};
inline constexpr std::uint32_t last_failure_reason = 29;

struct SetupObservation {
    Steinberg::Vst::ProcessSetup requested{};
    Steinberg::tresult result{};
    dsp::NvStatus preparation{};
    bool present{};
    bool preparation_attempted{};
    std::uint64_t sequence{};
};

struct TransitionObservation {
    Steinberg::int32 requested{}; // active/processing bool, or input bus count
    Steinberg::int32 output_buses{};
    Steinberg::tresult result{};
    bool present{};
    std::uint64_t sequence{};
};

struct FailureContext {
    SetupObservation setup{};
    Steinberg::Vst::ProcessSetup accepted_setup{};
    bool accepted_setup_present{};
    std::uint64_t accepted_setup_sequence{}, sequence{};
    TransitionObservation bus{}, activation{}, processing{};
    std::uint64_t calls{}; // process calls since construction, including rejected/zero-frame calls
    std::uint64_t resets{};
    std::uint32_t settings{};
    bool audio_shape_valid{};
    Steinberg::int32 buffer_direction{-1};
    Steinberg::int32 observed_input_channels{-1}, observed_output_channels{-1};
};

struct FailureSnapshot {
    std::uint32_t version{1};
    FailureReason reason{};
    FailureContext context{};
    Steinberg::int32 mode{}, sample_format{}, frames{}, input_buses{}, output_buses{};
    Steinberg::int32 configured_channels{}, input_channels{-1}, output_channels{-1};
    Steinberg::int32 buffer_direction{-1};   // 0 input, 1 output, -1 unavailable/not applicable
    Steinberg::int32 frame{-1}, channel{-1}; // -1: not applicable / unavailable
    // Bits 0..5: initialized/configured/active/processing/input bus/output bus;
    // bit 6: complete audio bus metadata was validated before capture.
    std::uint32_t flags{};
    std::uint32_t settings{};   // existing packed gain/bypass/state-generation snapshot
    std::uint32_t bus_active{}; // input/output bits 0/1
    Steinberg::uint64 input_silence{}, output_silence{};
    Steinberg::Vst::ParamID parameter{Steinberg::Vst::kNoParamId};
    Steinberg::int32 point{-1}, point_offset{-1};
    dsp::NvProcessResult dsp_result{dsp::NvStatus::ok};
    dsp::NvStepReport step{};
    bool dsp_result_present{}, step_present{};
};
static_assert(std::is_trivially_copyable_v<FailureSnapshot>);

// One-shot publication. Only the successful writer touches record_. Readers
// acquire Ready before reading immutable storage. No reset/reuse until destruction.
class FirstFailureCapture {
  public:
    void publish(const FailureSnapshot& snapshot) noexcept {
        std::uint32_t empty{};
        if (phase_.compare_exchange_strong(empty, 1, std::memory_order_relaxed)) {
            record_ = snapshot;
            phase_.store(2, std::memory_order_release);
        }
    }
    [[nodiscard]] const FailureSnapshot* get() const noexcept {
        return phase_.load(std::memory_order_acquire) == 2 ? &record_ : nullptr;
    }

  private:
    std::atomic<std::uint32_t> phase_{}; // 0 Empty, 1 Writing, 2 Ready (PDB inspection)
    FailureSnapshot record_{};
};
static_assert(std::atomic<std::uint32_t>::is_always_lock_free);

} // namespace amber_signal::vst3
#endif
