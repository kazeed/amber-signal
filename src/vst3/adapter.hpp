#ifndef AMBER_SIGNAL_VST3_ADAPTER_HPP
#define AMBER_SIGNAL_VST3_ADAPTER_HPP

#include "amber_signal/dsp/nv_nonlinear.hpp"
#include "failure_diagnostics.hpp"
#include "public.sdk/source/vst/vstaudioeffect.h"
#include "public.sdk/source/vst/vsteditcontroller.h"

#include <atomic>
#include <cstdint>

namespace amber_signal::vst3 {

namespace vst = Steinberg::Vst;
using Steinberg::int32;
using Steinberg::TBool;
using Steinberg::tresult;

// Persistent public identities. Never recycle these for a different model.
inline const Steinberg::FUID processor_id{0x3D0C2719, 0xC52740DC, 0xA67B157F, 0x2F858B91};
inline const Steinberg::FUID controller_id{0x5D1B75CF, 0xDC894340, 0xB49EDCD1, 0x0295EA28};
inline constexpr vst::ParamID gain_id = 0x1000;
inline constexpr vst::ParamID bypass_id = 0x1001;
inline constexpr vst::ParamID render_status_id = 0x1002;
inline constexpr vst::ParamID first_failure_id = 0x1003;

// Adapter engineering calibration; no claim about a console's dBu calibration.
inline constexpr double input_volts_per_sample = 0.5;   // G relative to V
inline constexpr double output_volts_per_sample = 10.0; // loaded P relative to bias

// SDK StringListParameter's three-bin normalization (canonical values 0, .5, 1).
[[nodiscard]] unsigned gain_index(double normalized) noexcept;

class Processor final : public vst::AudioEffect {
  public:
    Processor();
    static Steinberg::FUnknown* create(void*);
    tresult PLUGIN_API initialize(Steinberg::FUnknown* context) override;
    tresult PLUGIN_API terminate() override;
    tresult PLUGIN_API setBusArrangements(vst::SpeakerArrangement* inputs, int32 num_inputs,
                                          vst::SpeakerArrangement* outputs,
                                          int32 num_outputs) override;
    tresult PLUGIN_API canProcessSampleSize(int32 size) override;
    tresult PLUGIN_API setupProcessing(vst::ProcessSetup& setup) override;
    tresult PLUGIN_API setActive(TBool active) override;
    tresult PLUGIN_API setProcessing(TBool processing) override;
    tresult PLUGIN_API process(vst::ProcessData& data) noexcept override;
    tresult PLUGIN_API setState(Steinberg::IBStream* stream) override;
    tresult PLUGIN_API getState(Steinberg::IBStream* stream) override;
    // Null when disabled/not published. Pointer remains immutable and valid until destruction.
    [[nodiscard]] const FailureSnapshot* first_failure() const noexcept;
    Steinberg::uint32 PLUGIN_API getTailSamples() override { return vst::kInfiniteTail; }

  private:
    friend struct ProcessorTestAccess; // object-state observation in the bounded adapter tests
    template <class Sample> tresult process_audio(vst::ProcessData& data) noexcept;
    void reset() noexcept;
    void observe_setup(const vst::ProcessSetup& setup, tresult result, bool prepared = false,
                       dsp::NvStatus preparation = dsp::NvStatus::ok) noexcept;
    void reject(vst::ProcessData& data, FailureReason reason, int32 frame = -1, int32 channel = -1,
                vst::ParamID parameter = vst::kNoParamId, int32 point = -1, int32 offset = -1,
                const dsp::NvProcessResult* result = nullptr) noexcept;
    void publish_status(vst::ProcessData& data, double status) noexcept;
#if defined(AMBER_VST3_HOST_DIAGNOSTICS)
    FailureContext
        diagnostic_context_{}; // lifecycle writes obey SDK exclusion; setState never touches it
    FirstFailureCapture first_failure_{}; // intentionally survives all ordinary resets
#endif
    dsp::NvNonlinearProcessor engine_{};
    // Low bits: gain [0,2], bypass bit 2; high bits: state-restoration generation.
    // Lifecycle methods follow SDK exclusion rules. State snapshots cross threads atomically.
    std::atomic<std::uint32_t> settings_{};
    std::uint32_t generation_{};
    int32 channels_{2};
    bool initialized_{};
    bool configured_{};
    bool active_{};
    bool processing_{};
    bool invalid_{};
    bool was_wet_{};
};

class Controller final : public vst::EditController {
  public:
    static Steinberg::FUnknown* create(void*);
    tresult PLUGIN_API initialize(Steinberg::FUnknown* context) override;
    tresult PLUGIN_API setComponentState(Steinberg::IBStream* stream) override;
};

static_assert(std::atomic<std::uint32_t>::is_always_lock_free);
} // namespace amber_signal::vst3
#endif
