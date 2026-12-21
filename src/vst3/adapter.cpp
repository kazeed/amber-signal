#include "adapter.hpp"

#include "base/source/fstreamer.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace amber_signal::vst3 {
using namespace Steinberg;

namespace {
constexpr uint32 state_magic = 0x41534E56; // ASNV, little-endian uint32 fields
constexpr uint32 state_version = 1;
constexpr uint32 parameter_mask = 7;
constexpr uint32 generation_step = 8;

bool read_state(IBStream* stream, uint32& settings) {
    if (!stream) {
        return false;
    }
    IBStreamer reader{stream, kLittleEndian};
    uint32 magic{}, version{}, gain{}, bypass{};
    if (!reader.readInt32u(magic) || !reader.readInt32u(version) || !reader.readInt32u(gain) ||
        !reader.readInt32u(bypass) || magic != state_magic || version != state_version ||
        gain > 2 || bypass > 1) {
        return false;
    }
    settings = gain | (bypass << 2U);
    return true;
}

struct Cursor {
    vst::IParamValueQueue* queue{}; // borrowed for this process call only
    int32 index{};
    int32 count{};
    int32 offset{};
    double value{};

    bool load() noexcept {
        return !queue || index == count || queue->getPoint(index, offset, value) == kResultOk;
    }
    void apply(int32 frame, uint32& settings, bool gain) noexcept {
        if (queue && index < count && offset == frame) {
            if (gain) {
                settings = (settings & ~uint32{3}) | gain_index(value);
            } else {
                settings = (settings & ~uint32{4}) | (value >= 0.5 ? 4U : 0U);
            }
            ++index;
            // Every point was checked before touching any audio or electrical history.
            (void)load();
        }
    }
};

bool read_automation(vst::ProcessData& data, std::array<Cursor, 2>& cursors) noexcept {
    if (!data.inputParameterChanges) {
        return true;
    }
    const auto count = data.inputParameterChanges->getParameterCount();
    if (count < 0 || count > 64) {
        return false;
    }
    for (int32 q = 0; q < count; ++q) {
        auto* queue = data.inputParameterChanges->getParameterData(q);
        if (!queue) {
            return false;
        }
        const auto id = queue->getParameterId();
        if (id != gain_id && id != bypass_id) {
            continue;
        }
        auto& cursor = cursors[id == gain_id ? 0U : 1U];
        if (cursor.queue) {
            return false;
        }
        cursor.queue = queue;
        cursor.count = queue->getPointCount();
        if (cursor.count < 0 || cursor.count > std::max(data.numSamples, int32{1})) {
            return false;
        }
        int32 previous = -1;
        for (int32 point = 0; point < cursor.count; ++point) {
            int32 offset{};
            double value{};
            if (queue->getPoint(point, offset, value) != kResultOk || offset <= previous ||
                offset >= std::max(data.numSamples, int32{1}) || !std::isfinite(value) ||
                value < 0 || value > 1) {
                return false;
            }
            previous = offset;
        }
        if (!cursor.load()) {
            return false;
        }
    }
    return true;
}
} // namespace

unsigned gain_index(double normalized) noexcept {
    if (!std::isfinite(normalized) || normalized <= 0) {
        return 0;
    }
    if (normalized >= 1) {
        return 2;
    }
    return std::min(2U, static_cast<unsigned>(normalized * 3));
}

Processor::Processor() { setControllerClass(controller_id); }
FUnknown* Processor::create(void*) { return static_cast<vst::IAudioProcessor*>(new Processor); }
FUnknown* Controller::create(void*) { return static_cast<vst::IEditController*>(new Controller); }

tresult PLUGIN_API Processor::initialize(FUnknown* context) {
    if (initialized_) {
        return kResultFalse;
    }
    const auto result = AudioEffect::initialize(context);
    if (result != kResultOk) {
        return result;
    }
    channels_ = 2;
    addAudioInput(STR16("Input (0.5 V/sample at G)"), vst::SpeakerArr::kStereo);
    addAudioOutput(STR16("Output (10 V/sample at P)"), vst::SpeakerArr::kStereo);
    initialized_ = true;
    return kResultOk;
}

tresult PLUGIN_API Processor::terminate() {
    initialized_ = configured_ = active_ = processing_ = false;
    return AudioEffect::terminate();
}

tresult PLUGIN_API Processor::setBusArrangements(vst::SpeakerArrangement* inputs, int32 num_inputs,
                                                 vst::SpeakerArrangement* outputs,
                                                 int32 num_outputs) {
    if (!initialized_ || active_ || !inputs || !outputs || num_inputs != 1 || num_outputs != 1 ||
        inputs[0] != outputs[0] ||
        (inputs[0] != vst::SpeakerArr::kMono && inputs[0] != vst::SpeakerArr::kStereo)) {
        return kResultFalse;
    }
    const auto result = AudioEffect::setBusArrangements(inputs, num_inputs, outputs, num_outputs);
    if (result == kResultOk) {
        channels_ = inputs[0] == vst::SpeakerArr::kMono ? 1 : 2;
        configured_ = false; // layout requires a new preparation
    }
    return result;
}

tresult PLUGIN_API Processor::canProcessSampleSize(int32 size) {
    return size == vst::kSample32 || size == vst::kSample64 ? kResultTrue : kResultFalse;
}

tresult PLUGIN_API Processor::setupProcessing(vst::ProcessSetup& setup) {
    if (!initialized_ || active_ || setup.maxSamplesPerBlock <= 0 ||
        canProcessSampleSize(setup.symbolicSampleSize) != kResultTrue ||
        (setup.processMode != vst::kOffline && setup.processMode != vst::kRealtime &&
         setup.processMode != vst::kPrefetch) ||
        !std::isfinite(setup.sampleRate) || setup.sampleRate <= 0) {
        return kResultFalse;
    }
    configured_ = false;
    if (setup.processMode == vst::kOffline &&
        engine_.prepare(setup.sampleRate, static_cast<dsp::ChannelLayout>(channels_),
                        dsp::NvGain::open) != dsp::NvStatus::ok) {
        return kResultFalse;
    }
    const auto result = AudioEffect::setupProcessing(setup);
    configured_ = result == kResultOk;
    reset();
    return result;
}

void Processor::reset() noexcept {
    engine_.reset();
    invalid_ = was_wet_ = false;
    generation_ = settings_.load(std::memory_order_acquire) & ~parameter_mask;
}

tresult PLUGIN_API Processor::setActive(TBool active) {
    if (active && !configured_) {
        return kResultFalse;
    }
    active_ = active != 0;
    processing_ = false;
    reset();
    return AudioEffect::setActive(active);
}

tresult PLUGIN_API Processor::setProcessing(TBool processing) {
    if (processing && !active_) {
        return kResultFalse;
    }
    processing_ = processing != 0;
    reset();
    return kResultOk;
}

tresult PLUGIN_API Processor::setState(IBStream* stream) {
    uint32 state{};
    if (!read_state(stream, state)) {
        return kResultFalse;
    }
    auto old = settings_.load(std::memory_order_relaxed);
    while (!settings_.compare_exchange_weak(old,
                                            ((old + generation_step) & ~parameter_mask) | state,
                                            std::memory_order_release, std::memory_order_relaxed)) {
    }
    return kResultOk;
}

tresult PLUGIN_API Processor::getState(IBStream* stream) {
    if (!stream) {
        return kInvalidArgument;
    }
    const auto state = settings_.load(std::memory_order_acquire);
    IBStreamer writer{stream, kLittleEndian};
    return writer.writeInt32u(state_magic) && writer.writeInt32u(state_version) &&
                   writer.writeInt32u(state & 3U) && writer.writeInt32u((state >> 2U) & 1U)
               ? kResultOk
               : kResultFalse;
}

void Processor::publish_status(vst::ProcessData& data, double status) noexcept {
    if (data.outputParameterChanges) {
        int32 index{};
        if (auto* queue = data.outputParameterChanges->addParameterData(render_status_id, index)) {
            (void)queue->addPoint(std::max(int32{0}, data.numSamples - 1), status, index);
        }
    }
}

template <class Sample> tresult Processor::process_audio(vst::ProcessData& data) noexcept {
    std::array<Cursor, 2> cursors{};
    const bool valid_events = read_automation(data, cursors);
    auto original = settings_.load(std::memory_order_acquire);
    auto settings = original;
    if ((settings & ~parameter_mask) != generation_) {
        reset();
        generation_ = original & ~parameter_mask;
    }
    const bool offline =
        processSetup.processMode == vst::kOffline && data.processMode == vst::kOffline;
    // A malformed offline call is an invalid render, never an implicit offline request.
    const bool mode_mismatch = !offline && (data.processMode == vst::kOffline ||
                                            processSetup.processMode == vst::kOffline);
    if (!valid_events || mode_mismatch ||
        (data.processMode != vst::kRealtime && data.processMode != vst::kPrefetch &&
         data.processMode != vst::kOffline)) {
        invalid_ = true;
    }
    if (!offline) {
        // Clear history on leaving wet mode; dry audio never advances the solver.
        if (was_wet_) {
            engine_.reset();
        }
        was_wet_ = false;
    }
    if (data.numSamples == 0) {
        if (valid_events) {
            cursors[0].apply(0, settings, true);
            cursors[1].apply(0, settings, false);
        }
    } else {
        auto** input = [&] {
            if constexpr (sizeof(Sample) == sizeof(float)) {
                return data.inputs[0].channelBuffers32;
            } else {
                return data.inputs[0].channelBuffers64;
            }
        }();
        auto** output = [&] {
            if constexpr (sizeof(Sample) == sizeof(float)) {
                return data.outputs[0].channelBuffers32;
            } else {
                return data.outputs[0].channelBuffers64;
            }
        }();
        if (!input || !output) {
            invalid_ = true;
            publish_status(data, 1);
            return kInvalidArgument;
        }
        for (int32 channel = 0; channel < channels_; ++channel) {
            if (!input[channel] || !output[channel]) {
                invalid_ = true;
                publish_status(data, 1);
                return kInvalidArgument;
            }
        }
        data.outputs[0].silenceFlags = 0;
        for (int32 frame = 0; frame < data.numSamples; ++frame) {
            if (valid_events) {
                cursors[0].apply(frame, settings, true);
                cursors[1].apply(frame, settings, false);
            }
            const bool wet = offline && (settings & 4U) == 0 && !invalid_;
            if (wet != was_wet_) {
                engine_.reset(); // bypass/resume starts from bias, independent of dry duration
                was_wet_ = wet;
            }
            std::array<double, 2> volts{}, rendered{};
            std::array<dsp::NvNonlinearProcessor::InputChannel, 2> in{};
            std::array<dsp::NvNonlinearProcessor::OutputChannel, 2> out{};
            for (int32 channel = 0; channel < channels_; ++channel) {
                const auto c = static_cast<std::size_t>(channel);
                const double sample = (data.inputs[0].silenceFlags & (uint64{1} << channel)) != 0
                                          ? 0.0
                                          : static_cast<double>(input[channel][frame]);
                if (!std::isfinite(sample)) {
                    invalid_ = true;
                }
                volts[c] = sample * input_volts_per_sample;
                in[c] = {&volts[c], 1};
                out[c] = {&rendered[c], 1};
                // Read all channels before writes, supporting corresponding in-place planes.
                rendered[c] = sample;
            }
            if (wet && !invalid_) {
                const std::array events{
                    dsp::NvGainEvent{0, static_cast<dsp::NvGain>(settings & 3U)}};
                const auto count = static_cast<std::size_t>(channels_);
                const auto result =
                    engine_.process({in.data(), count}, {out.data(), count}, events);
                if (result.status != dsp::NvStatus::ok || result.failed_steps != 0 ||
                    result.non_finite_inputs != 0) {
                    invalid_ = true;
                }
                for (auto& sample : rendered) {
                    sample /= output_volts_per_sample;
                }
            }
            for (int32 channel = 0; channel < channels_; ++channel) {
                const auto sample = rendered[static_cast<std::size_t>(channel)];
                if (!std::isfinite(sample) ||
                    std::abs(sample) > static_cast<double>(std::numeric_limits<Sample>::max())) {
                    invalid_ = true;
                }
                output[channel][frame] = invalid_ ? Sample{0} : static_cast<Sample>(sample);
            }
        }
        if (invalid_) {
            for (int32 channel = 0; channel < channels_; ++channel) {
                std::fill_n(output[channel], data.numSamples, Sample{0});
            }
            data.outputs[0].silenceFlags = (uint64{1} << channels_) - 1U;
        }
    }
    // A concurrent state restore wins and is applied/reset at the next block boundary.
    (void)settings_.compare_exchange_strong(original, settings, std::memory_order_release,
                                            std::memory_order_relaxed);
    publish_status(data, invalid_ ? 1.0 : (offline ? 0.5 : 0.0));
    return invalid_ ? kResultFalse : kResultOk;
}

tresult PLUGIN_API Processor::process(vst::ProcessData& data) noexcept {
    if (!configured_ || !active_ || !processing_ || data.numSamples < 0 ||
        data.numSamples > processSetup.maxSamplesPerBlock ||
        data.symbolicSampleSize != processSetup.symbolicSampleSize ||
        (data.numSamples > 0 &&
         (data.numInputs != 1 || data.numOutputs != 1 || !data.inputs || !data.outputs ||
          data.inputs[0].numChannels != channels_ || data.outputs[0].numChannels != channels_))) {
        invalid_ = true;
        publish_status(data, 1);
        return kInvalidArgument;
    }
    return data.symbolicSampleSize == vst::kSample32 ? process_audio<float>(data)
                                                     : process_audio<double>(data);
}

tresult PLUGIN_API Controller::initialize(FUnknown* context) {
    const auto result = EditController::initialize(context);
    if (result != kResultOk) {
        return result;
    }
    auto* gain = new vst::StringListParameter(STR16("NV T-V shunt (isolated)"), gain_id);
    gain->appendString(STR16("Open"));
    gain->appendString(STR16("330 ohms"));
    gain->appendString(STR16("120 ohms"));
    parameters.addParameter(gain); // SDK container assumes reference-counted ownership
    parameters.addParameter(STR16("Bypass"), nullptr, 1, 0,
                            vst::ParameterInfo::kCanAutomate | vst::ParameterInfo::kIsBypass,
                            static_cast<int32>(bypass_id));
    auto* status = new vst::StringListParameter(
        STR16("Render status (discard if invalid)"), render_status_id, nullptr,
        vst::ParameterInfo::kIsReadOnly | vst::ParameterInfo::kIsList);
    status->appendString(STR16("Dry / unsupported mode"));
    status->appendString(STR16("Offline: no failure so far"));
    status->appendString(STR16("INVALID: discard whole render"));
    parameters.addParameter(status);
    return kResultOk;
}

tresult PLUGIN_API Controller::setComponentState(IBStream* stream) {
    uint32 settings{};
    if (!read_state(stream, settings)) {
        return kResultFalse;
    }
    (void)setParamNormalized(gain_id, static_cast<double>(settings & 3U) / 2.0);
    (void)setParamNormalized(bypass_id, (settings & 4U) != 0 ? 1 : 0);
    return kResultOk;
}
} // namespace amber_signal::vst3
