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

struct AutomationFailure {
    FailureReason reason{};
    vst::ParamID parameter{vst::kNoParamId};
    int32 point{-1}, offset{-1};
};

AutomationFailure read_automation(vst::ProcessData& data, std::array<Cursor, 2>& cursors) noexcept {
    if (!data.inputParameterChanges) {
        return {};
    }
    const auto count = data.inputParameterChanges->getParameterCount();
    if (count < 0 || count > 64) {
        return {FailureReason::automation_queues};
    }
    for (int32 q = 0; q < count; ++q) {
        auto* queue = data.inputParameterChanges->getParameterData(q);
        if (!queue) {
            return {FailureReason::automation_storage};
        }
        const auto id = queue->getParameterId();
        if (id != gain_id && id != bypass_id) {
            continue;
        }
        auto& cursor = cursors[id == gain_id ? 0U : 1U];
        if (cursor.queue) {
            return {FailureReason::automation_duplicate, id};
        }
        cursor.queue = queue;
        cursor.count = queue->getPointCount();
        if (cursor.count < 0 || cursor.count > std::max(data.numSamples, int32{1})) {
            return {FailureReason::automation_points, id};
        }
        int32 previous = -1;
        for (int32 point = 0; point < cursor.count; ++point) {
            int32 offset{};
            double value{};
            if (queue->getPoint(point, offset, value) != kResultOk) {
                return {FailureReason::automation_read, id, point};
            }
            if (offset <= previous || offset >= std::max(data.numSamples, int32{1})) {
                return {FailureReason::automation_offset, id, point, offset};
            }
            if (!std::isfinite(value) || value < 0 || value > 1) {
                return {FailureReason::automation_value, id, point, offset};
            }
            previous = offset;
        }
        if (!cursor.load()) {
            return {FailureReason::automation_read, id, 0};
        }
    }
    return {};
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
#if defined(AMBER_VST3_HOST_DIAGNOSTICS)
        diagnostic_context_.bus = {num_inputs, num_outputs, kResultFalse, true,
                                   ++diagnostic_context_.sequence};
#endif
        return kResultFalse;
    }
    const auto result = AudioEffect::setBusArrangements(inputs, num_inputs, outputs, num_outputs);
    if (result == kResultOk) {
        channels_ = inputs[0] == vst::SpeakerArr::kMono ? 1 : 2;
        configured_ = false; // layout requires a new preparation
    }
#if defined(AMBER_VST3_HOST_DIAGNOSTICS)
    diagnostic_context_.bus = {num_inputs, num_outputs, result, true,
                               ++diagnostic_context_.sequence};
#endif
    return result;
}

tresult PLUGIN_API Processor::canProcessSampleSize(int32 size) {
    return size == vst::kSample32 || size == vst::kSample64 ? kResultTrue : kResultFalse;
}

void Processor::observe_setup(const vst::ProcessSetup& setup, tresult result, bool prepared,
                              dsp::NvStatus preparation) noexcept {
#if defined(AMBER_VST3_HOST_DIAGNOSTICS)
    diagnostic_context_.setup = {setup, result,   preparation,
                                 true,  prepared, ++diagnostic_context_.sequence};
    if (result == kResultOk) {
        diagnostic_context_.accepted_setup = setup;
        diagnostic_context_.accepted_setup_present = true;
        diagnostic_context_.accepted_setup_sequence = diagnostic_context_.sequence;
    }
#else
    (void)setup;
    (void)result;
    (void)prepared;
    (void)preparation;
#endif
}

tresult PLUGIN_API Processor::setupProcessing(vst::ProcessSetup& setup) {
    if (!initialized_ || active_ || setup.maxSamplesPerBlock <= 0 ||
        canProcessSampleSize(setup.symbolicSampleSize) != kResultTrue ||
        (setup.processMode != vst::kOffline && setup.processMode != vst::kRealtime &&
         setup.processMode != vst::kPrefetch) ||
        !std::isfinite(setup.sampleRate) || setup.sampleRate <= 0) {
        observe_setup(setup, kResultFalse);
        return kResultFalse;
    }
    configured_ = false;
    dsp::NvStatus preparation{dsp::NvStatus::ok};
    if (setup.processMode == vst::kOffline) {
        preparation = engine_.prepare(setup.sampleRate, static_cast<dsp::ChannelLayout>(channels_),
                                      dsp::NvGain::open);
        if (preparation != dsp::NvStatus::ok) {
            observe_setup(setup, kResultFalse, true, preparation);
            return kResultFalse;
        }
    }
    const auto result = AudioEffect::setupProcessing(setup);
    configured_ = result == kResultOk;
    reset();
    observe_setup(setup, result, setup.processMode == vst::kOffline, preparation);
    return result;
}

void Processor::reset() noexcept {
#if defined(AMBER_VST3_HOST_DIAGNOSTICS)
    ++diagnostic_context_.resets;
#endif
    engine_.reset();
    invalid_ = was_wet_ = false;
    generation_ = settings_.load(std::memory_order_acquire) & ~parameter_mask;
}

tresult PLUGIN_API Processor::setActive(TBool active) {
    if (active && !configured_) {
#if defined(AMBER_VST3_HOST_DIAGNOSTICS)
        diagnostic_context_.activation = {active, 0, kResultFalse, true,
                                          ++diagnostic_context_.sequence};
#endif
        return kResultFalse;
    }
    active_ = active != 0;
    processing_ = false;
    reset();
    const auto result = AudioEffect::setActive(active);
#if defined(AMBER_VST3_HOST_DIAGNOSTICS)
    diagnostic_context_.activation = {active, 0, result, true, ++diagnostic_context_.sequence};
#endif
    return result;
}

tresult PLUGIN_API Processor::setProcessing(TBool processing) {
    if (processing && !active_) {
#if defined(AMBER_VST3_HOST_DIAGNOSTICS)
        diagnostic_context_.processing = {processing, 0, kResultFalse, true,
                                          ++diagnostic_context_.sequence};
#endif
        return kResultFalse;
    }
    processing_ = processing != 0;
    reset();
#if defined(AMBER_VST3_HOST_DIAGNOSTICS)
    diagnostic_context_.processing = {processing, 0, kResultOk, true,
                                      ++diagnostic_context_.sequence};
#endif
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

const FailureSnapshot* Processor::first_failure() const noexcept {
#if defined(AMBER_VST3_HOST_DIAGNOSTICS)
    return first_failure_.get();
#else
    return nullptr;
#endif
}

void Processor::reject(vst::ProcessData& data, FailureReason reason, int32 frame, int32 channel,
                       vst::ParamID parameter, int32 point, int32 offset,
                       const dsp::NvProcessResult* result) noexcept {
#if defined(AMBER_VST3_HOST_DIAGNOSTICS)
    if (!invalid_ && !first_failure_.get()) {
        FailureSnapshot record{};
        record.reason = reason;
        record.context = diagnostic_context_;
        record.mode = data.processMode;
        record.sample_format = data.symbolicSampleSize;
        record.frames = data.numSamples;
        record.input_buses = data.numInputs;
        record.output_buses = data.numOutputs;
        record.configured_channels = channels_;
        record.input_channels = diagnostic_context_.observed_input_channels;
        record.output_channels = diagnostic_context_.observed_output_channels;
        record.frame = frame;
        record.channel = channel;
        record.buffer_direction = diagnostic_context_.buffer_direction;
        record.settings = diagnostic_context_.settings;
        record.parameter = parameter;
        record.point = point;
        record.point_offset = offset;
        record.flags = (initialized_ ? 1U : 0U) | (configured_ ? 2U : 0U) | (active_ ? 4U : 0U) |
                       (processing_ ? 8U : 0U) | (data.inputs ? 16U : 0U) |
                       (data.outputs ? 32U : 0U);
        // Zero-frame calls may omit all audio storage. Never inspect it in that case.
        if (diagnostic_context_.audio_shape_valid) {
            record.flags |= 64U;
            if (data.numInputs > 0 && data.inputs) {
                record.input_channels = data.inputs[0].numChannels;
                record.input_silence = data.inputs[0].silenceFlags;
            }
            if (data.numOutputs > 0 && data.outputs) {
                record.output_channels = data.outputs[0].numChannels;
                record.output_silence = data.outputs[0].silenceFlags;
            }
        }
        if (initialized_) {
            record.bus_active = (getAudioInput(0)->isActive() ? 1U : 0U) |
                                (getAudioOutput(0)->isActive() ? 2U : 0U);
        }
        if (result) {
            record.dsp_result = *result;
            record.dsp_result_present = true;
            if (result->non_finite_inputs != 0) {
                record.reason = FailureReason::dsp_nonfinite_input;
            } else if (result->failed_steps != 0) {
                for (int32 c = 0; c < channels_; ++c) {
                    const auto step = engine_.last_step(static_cast<std::size_t>(c));
                    if (step && step->status != dsp::NvStepStatus::converged) {
                        record.step = *step;
                        record.step_present = true;
                        record.channel = c;
                        switch (step->status) {
                        case dsp::NvStepStatus::model_domain:
                            record.reason = FailureReason::dsp_model_domain;
                            break;
                        case dsp::NvStepStatus::singular:
                            record.reason = FailureReason::dsp_singular;
                            break;
                        case dsp::NvStepStatus::no_descent:
                            record.reason = FailureReason::dsp_no_descent;
                            break;
                        case dsp::NvStepStatus::iteration_limit:
                            record.reason = FailureReason::dsp_iteration_limit;
                            break;
                        case dsp::NvStepStatus::converged:
                            break;
                        }
                        break;
                    }
                }
            }
        }
        first_failure_.publish(record);
    }
#else
    (void)data;
    (void)reason;
    (void)frame;
    (void)channel;
    (void)parameter;
    (void)point;
    (void)offset;
    (void)result;
#endif
    invalid_ = true;
}

void Processor::publish_status(vst::ProcessData& data, double status) noexcept {
    if (data.outputParameterChanges) {
        const int32 offset = data.numSamples > 0 ? data.numSamples - 1 : 0;
        int32 index{};
        if (auto* queue = data.outputParameterChanges->addParameterData(render_status_id, index)) {
            (void)queue->addPoint(offset, status, index);
        }
#if defined(AMBER_VST3_HOST_DIAGNOSTICS)
        if (auto* queue = data.outputParameterChanges->addParameterData(first_failure_id, index)) {
            const auto* record = first_failure();
            const auto code = record ? static_cast<std::uint32_t>(record->reason) : 0U;
            (void)queue->addPoint(offset, static_cast<double>(code) / last_failure_reason, index);
        }
#endif
    }
}

template <class Sample> tresult Processor::process_audio(vst::ProcessData& data) noexcept {
    std::array<Cursor, 2> cursors{};
    const auto automation = read_automation(data, cursors);
    const bool valid_events = automation.reason == FailureReason::none;
    auto original = settings_.load(std::memory_order_acquire);
    auto settings = original;
#if defined(AMBER_VST3_HOST_DIAGNOSTICS)
    diagnostic_context_.settings = settings;
#endif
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
        reject(data,
               !valid_events
                   ? automation.reason
                   : (mode_mismatch ? FailureReason::mode_mismatch : FailureReason::unknown_mode),
               -1, -1, automation.parameter, automation.point, automation.offset);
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
#if defined(AMBER_VST3_HOST_DIAGNOSTICS)
            diagnostic_context_.buffer_direction = input ? 1 : 0;
#endif
            reject(data, FailureReason::channel_arrays);
            publish_status(data, 1);
            return kInvalidArgument;
        }
        for (int32 channel = 0; channel < channels_; ++channel) {
            if (!input[channel] || !output[channel]) {
#if defined(AMBER_VST3_HOST_DIAGNOSTICS)
                diagnostic_context_.buffer_direction = input[channel] ? 1 : 0;
#endif
                reject(data, FailureReason::channel_plane, -1, channel);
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
#if defined(AMBER_VST3_HOST_DIAGNOSTICS)
            diagnostic_context_.settings = settings;
#endif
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
                    reject(data, FailureReason::nonfinite_input, frame, channel);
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
                    reject(data, FailureReason::dsp_api, frame, -1, vst::kNoParamId, -1, -1,
                           &result);
                }
                for (auto& sample : rendered) {
                    sample /= output_volts_per_sample;
                }
            }
            for (int32 channel = 0; channel < channels_; ++channel) {
                const auto sample = rendered[static_cast<std::size_t>(channel)];
                if (!std::isfinite(sample) ||
                    std::abs(sample) > static_cast<double>(std::numeric_limits<Sample>::max())) {
                    reject(data,
                           !std::isfinite(sample) ? FailureReason::nonfinite_output
                                                  : FailureReason::output_range,
                           frame, channel);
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
#if defined(AMBER_VST3_HOST_DIAGNOSTICS)
    ++diagnostic_context_.calls;
    ++diagnostic_context_.sequence;
    diagnostic_context_.buffer_direction = -1;
    diagnostic_context_.audio_shape_valid = false;
    diagnostic_context_.observed_input_channels = -1;
    diagnostic_context_.observed_output_channels = -1;
    diagnostic_context_.settings = settings_.load(std::memory_order_acquire);
#endif
    if (!configured_ || !active_ || !processing_ || data.numSamples < 0 ||
        data.numSamples > processSetup.maxSamplesPerBlock ||
        data.symbolicSampleSize != processSetup.symbolicSampleSize ||
        (data.numSamples > 0 &&
         (data.numInputs != 1 || data.numOutputs != 1 || !data.inputs || !data.outputs ||
          data.inputs[0].numChannels != channels_ || data.outputs[0].numChannels != channels_))) {
        // Preserve the original guard/short-circuit order, including zero-frame handling.
        FailureReason reason = FailureReason::not_configured;
        if (configured_) {
            if (!active_) {
                reason = FailureReason::not_active;
            } else if (!processing_) {
                reason = FailureReason::not_processing;
            } else if (data.numSamples < 0) {
                reason = FailureReason::negative_frames;
            } else if (data.numSamples > processSetup.maxSamplesPerBlock) {
                reason = FailureReason::block_limit;
            } else if (data.symbolicSampleSize != processSetup.symbolicSampleSize) {
                reason = FailureReason::sample_format;
            } else if (data.numInputs != 1 || data.numOutputs != 1) {
                reason = FailureReason::bus_count;
            } else if (!data.inputs || !data.outputs) {
                reason = FailureReason::bus_storage;
            } else {
                reason = FailureReason::channel_count;
            }
        }
#if defined(AMBER_VST3_HOST_DIAGNOSTICS)
        if (reason == FailureReason::channel_count) {
            // Mirror only the channel reads reached by the original short-circuit guard.
            diagnostic_context_.buffer_direction = data.inputs[0].numChannels == channels_ ? 1 : 0;
            diagnostic_context_.observed_input_channels = data.inputs[0].numChannels;
            if (data.inputs[0].numChannels == channels_) {
                diagnostic_context_.observed_output_channels = data.outputs[0].numChannels;
            }
        } else if (reason == FailureReason::bus_storage) {
            diagnostic_context_.buffer_direction = data.inputs ? 1 : 0;
        }
#endif
        reject(data, reason);
        publish_status(data, 1);
        return kInvalidArgument;
    }
#if defined(AMBER_VST3_HOST_DIAGNOSTICS)
    diagnostic_context_.audio_shape_valid = data.numSamples > 0;
#endif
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
#if defined(AMBER_VST3_HOST_DIAGNOSTICS)
    auto* first =
        new vst::StringListParameter(STR16("First failure reason"), first_failure_id, nullptr,
                                     vst::ParameterInfo::kIsReadOnly | vst::ParameterInfo::kIsList);
    first->appendString(STR16("0: None captured"));
    first->appendString(STR16("1: Not configured"));
    first->appendString(STR16("2: Not active"));
    first->appendString(STR16("3: Not processing"));
    first->appendString(STR16("4: Negative frames"));
    first->appendString(STR16("5: Block limit"));
    first->appendString(STR16("6: Sample format"));
    first->appendString(STR16("7: Bus count"));
    first->appendString(STR16("8: Bus storage"));
    first->appendString(STR16("9: Channel count"));
    first->appendString(STR16("10: Channel arrays"));
    first->appendString(STR16("11: Channel plane"));
    first->appendString(STR16("12: Mode mismatch"));
    first->appendString(STR16("13: Unknown mode"));
    first->appendString(STR16("14: Automation queue count"));
    first->appendString(STR16("15: Automation storage"));
    first->appendString(STR16("16: Duplicate parameter queue"));
    first->appendString(STR16("17: Automation point count"));
    first->appendString(STR16("18: Automation point read"));
    first->appendString(STR16("19: Automation offset"));
    first->appendString(STR16("20: Automation value"));
    first->appendString(STR16("21: Nonfinite input"));
    first->appendString(STR16("22: DSP API result"));
    first->appendString(STR16("23: DSP model domain"));
    first->appendString(STR16("24: DSP singular"));
    first->appendString(STR16("25: DSP no descent"));
    first->appendString(STR16("26: DSP iteration limit"));
    first->appendString(STR16("27: DSP nonfinite input"));
    first->appendString(STR16("28: Nonfinite output"));
    first->appendString(STR16("29: Output range"));
    parameters.addParameter(first);
#endif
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
