#include "adapter.hpp"

#include "base/source/fstreamer.h"
#include "public.sdk/source/common/memorystream.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <new>
#include <numbers>
#include <string_view>
#include <type_traits>

namespace {
thread_local bool observe_allocations{};
thread_local std::size_t allocations{};
} // namespace

void* operator new(std::size_t size) {
    if (observe_allocations) {
        ++allocations;
    }
    if (auto* pointer = std::malloc(size == 0 ? 1 : size)) {
        return pointer;
    }
    throw std::bad_alloc{};
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* pointer) noexcept { std::free(pointer); }
void operator delete[](void* pointer) noexcept { ::operator delete(pointer); }
void operator delete(void* pointer, std::size_t) noexcept { ::operator delete(pointer); }
void operator delete[](void* pointer, std::size_t) noexcept { ::operator delete(pointer); }

#if defined(__linux__)
// Observe direct C allocation calls too, including statically linked SDK objects.
extern "C" {
void* __real_malloc(std::size_t);
void* __real_calloc(std::size_t, std::size_t);
void* __real_realloc(void*, std::size_t);
void* __real_aligned_alloc(std::size_t, std::size_t);
void* __wrap_malloc(std::size_t size) {
    if (observe_allocations) {
        ++allocations;
    }
    return __real_malloc(size);
}
void* __wrap_calloc(std::size_t count, std::size_t size) {
    if (observe_allocations) {
        ++allocations;
    }
    return __real_calloc(count, size);
}
void* __wrap_realloc(void* pointer, std::size_t size) {
    if (observe_allocations) {
        ++allocations;
    }
    return __real_realloc(pointer, size);
}
void* __wrap_aligned_alloc(std::size_t alignment, std::size_t size) {
    if (observe_allocations) {
        ++allocations;
    }
    return __real_aligned_alloc(alignment, size);
}
}
#endif

namespace amber_signal::vst3 {
struct ProcessorTestAccess {
    static auto history(const Processor& processor) noexcept {
        static_assert(std::is_trivially_copyable_v<dsp::NvNonlinearProcessor>);
        std::array<unsigned char, sizeof(dsp::NvNonlinearProcessor)> bytes{};
        std::memcpy(bytes.data(), &processor.engine_, bytes.size());
        return bytes;
    }
};
} // namespace amber_signal::vst3

namespace {
using namespace Steinberg;
using namespace amber_signal::vst3;
namespace dsp = amber_signal::dsp;

void require(bool ok, std::string_view message) {
    if (!ok) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}
void point(vst::ParameterChanges& changes, vst::ParamID id, int32 offset, double value) {
    int32 index{};
    auto* queue = changes.addParameterData(id, index);
    require(queue && queue->addPoint(offset, value, index) == kResultOk,
            "add host parameter point");
}
void rewind(MemoryStream& stream) {
    require(stream.seek(0, IBStream::kIBSeekSet, nullptr) == kResultOk, "rewind state");
}
void state(MemoryStream& stream, uint32 gain, uint32 bypass, uint32 version = 1) {
    IBStreamer writer{&stream, kLittleEndian};
    require(writer.writeInt32u(0x41534E56) && writer.writeInt32u(version) &&
                writer.writeInt32u(gain) && writer.writeInt32u(bypass),
            "write fixture state");
    rewind(stream);
}

struct Fixture {
    vst::HostApplication host;
    Processor processor;
    vst::ParameterChanges changes{2}, status{1}; // host provisions storage before process()
    std::array<std::array<double, 128>, 2> input{}, output{};
    std::array<double*, 2> in{input[0].data(), input[1].data()};
    std::array<double*, 2> out{output[0].data(), output[1].data()};
    vst::AudioBusBuffers bus_in{}, bus_out{};
    vst::ProcessData data{};
    int32 channels;

    explicit Fixture(int32 channel_count = 2) : channels{channel_count} {
        require(processor.initialize(&host) == kResultOk, "processor initialize");
        require(processor.initialize(&host) != kResultOk, "duplicate initialize rejected");
        auto arrangement = channels == 1 ? vst::SpeakerArr::kMono : vst::SpeakerArr::kStereo;
        require(processor.setBusArrangements(&arrangement, 1, &arrangement, 1) == kResultOk,
                "mono/stereo negotiation");
        bus_in.numChannels = bus_out.numChannels = channels;
        bus_in.channelBuffers64 = in.data();
        bus_out.channelBuffers64 = out.data();
        data.symbolicSampleSize = vst::kSample64;
        data.numSamples = 128;
        data.numInputs = data.numOutputs = 1;
        data.inputs = &bus_in;
        data.outputs = &bus_out;
        data.inputParameterChanges = &changes;
        data.outputParameterChanges = &status;
        for (std::size_t i = 0; i < input[0].size(); ++i) {
            input[0][i] = 0.0002 * std::sin(2 * std::numbers::pi * static_cast<double>(i) / 96);
        }
        start(vst::kOffline);
    }
    ~Fixture() {
        (void)processor.setProcessing(false);
        (void)processor.setActive(false);
        require(processor.terminate() == kResultOk, "processor terminate");
    }
    void start(int32 mode, double rate = 96000) {
        (void)processor.setProcessing(false);
        (void)processor.setActive(false);
        vst::ProcessSetup setup{mode, vst::kSample64, 128, rate};
        require(processor.setupProcessing(setup) == kResultOk, "setup processing");
        require(processor.setActive(true) == kResultOk, "activate");
        require(processor.setProcessing(true) == kResultOk, "start processing");
        data.processMode = mode;
    }
    tresult run() {
        status.clearQueue();
        allocations = 0;
        observe_allocations = true;
        const auto result = processor.process(data);
        observe_allocations = false;
        require(allocations == 0, "processing allocated heap memory");
        return result;
    }
    double render_status() {
        auto* queue = status.getParameterData(0);
        int32 offset{};
        double value{};
        require(queue && queue->getParameterId() == render_status_id &&
                    queue->getPoint(0, offset, value) == kResultOk,
                "host-visible status point");
        return value;
    }
};

void lifecycle_and_state() {
    static_assert(gain_id == 0x1000 && bypass_id == 0x1001 && render_status_id == 0x1002);
    char id_text[33]{};
    processor_id.toString(id_text);
    require(std::string_view{id_text} == "3D0C2719C52740DCA67B157F2F858B91",
            "stable processor UID");
    controller_id.toString(id_text);
    require(std::string_view{id_text} == "5D1B75CFDC894340B49EDCD10295EA28",
            "stable controller UID");
    Fixture fixture;
    Controller controller;
    require(controller.initialize(&fixture.host) == kResultOk, "controller initialize");
    require(controller.getParameterCount() == 3 && controller.createView("editor") == nullptr,
            "three parameters, generic host UI");
    TUID controller_uid{};
    require(fixture.processor.getControllerClassId(controller_uid) == kResultOk &&
                controller_id == FUID::fromTUID(controller_uid),
            "registered controller UID");
    vst::ParameterInfo info{};
    require(controller.getParameterInfo(0, info) == kResultOk && info.id == gain_id &&
                info.stepCount == 2 && (info.flags & vst::ParameterInfo::kCanAutomate),
            "gain metadata");
    require(controller.getParameterInfo(1, info) == kResultOk && info.id == bypass_id &&
                (info.flags & vst::ParameterInfo::kIsBypass),
            "bypass metadata");
    require(controller.getParameterInfo(2, info) == kResultOk && info.id == render_status_id &&
                (info.flags & vst::ParameterInfo::kIsReadOnly),
            "read-only failure metadata");
    for (unsigned index = 0; index <= 300; ++index) {
        const double normalized = static_cast<double>(index) / 300;
        require(controller.normalizedParamToPlain(gain_id, normalized) == gain_index(normalized),
                "processor/controller normalization agrees");
    }
    for (uint32 gain = 0; gain < 3; ++gain) {
        for (uint32 bypass = 0; bypass < 2; ++bypass) {
            MemoryStream source;
            state(source, gain, bypass);
            require(fixture.processor.setState(&source) == kResultOk, "restore processor state");
            MemoryStream saved;
            require(fixture.processor.getState(&saved) == kResultOk && saved.getSize() == 16,
                    "versioned fixed state size");
            rewind(saved);
            require(controller.setComponentState(&saved) == kResultOk &&
                        controller.getParamNormalized(gain_id) == static_cast<double>(gain) / 2 &&
                        controller.getParamNormalized(bypass_id) == bypass,
                    "controller state round trip");
        }
    }
    for (const auto version : {0U, 2U}) {
        MemoryStream bad;
        state(bad, 0, 0, version);
        require(fixture.processor.setState(&bad) != kResultOk, "unknown state version rejected");
    }
    MemoryStream bad;
    state(bad, 3, 0);
    require(fixture.processor.setState(&bad) != kResultOk, "invalid gain state rejected");
    MemoryStream truncated;
    require(fixture.processor.setState(&truncated) != kResultOk, "truncated state rejected");
    auto mono = vst::SpeakerArr::kMono;
    require(fixture.processor.setBusArrangements(&mono, 1, &mono, 1) != kResultOk,
            "layout change while active rejected");
    require(fixture.processor.canProcessSampleSize(vst::kSample32) == kResultOk &&
                fixture.processor.canProcessSampleSize(99) != kResultOk,
            "sample format negotiation");
    require(controller.terminate() == kResultOk, "controller terminate");
}

void calibrated_mapping_and_automation() {
    for (const int32 channels : {1, 2}) {
        for (const double rate : {44100.0, 48000.0, 88200.0, 96000.0}) {
            Fixture fixture{channels};
            fixture.start(vst::kOffline, rate);
            point(fixture.changes, gain_id, 0, 0);
            point(fixture.changes, gain_id, 17, 0.5);
            point(fixture.changes, gain_id, 79, 1);
            require(fixture.run() == kResultOk && fixture.render_status() == 0.5,
                    "offline success reported");
            dsp::NvNonlinearProcessor reference;
            require(reference.prepare(rate, static_cast<dsp::ChannelLayout>(channels),
                                      dsp::NvGain::open) == dsp::NvStatus::ok,
                    "reference prepare");
            std::array<std::array<double, 128>, 2> volts{}, expected{};
            std::array<dsp::NvNonlinearProcessor::InputChannel, 2> input{};
            std::array<dsp::NvNonlinearProcessor::OutputChannel, 2> output{};
            for (std::size_t c = 0; c < static_cast<std::size_t>(channels); ++c) {
                for (std::size_t i = 0; i < volts[c].size(); ++i) {
                    volts[c][i] = fixture.input[c][i] * 0.5;
                }
                input[c] = volts[c];
                output[c] = expected[c];
            }
            const std::array events{dsp::NvGainEvent{0, dsp::NvGain::open},
                                    dsp::NvGainEvent{17, dsp::NvGain::shunt_330_ohms},
                                    dsp::NvGainEvent{79, dsp::NvGain::shunt_120_ohms}};
            const auto count = static_cast<std::size_t>(channels);
            require(
                reference.process({input.data(), count}, {output.data(), count}, events).status ==
                    dsp::NvStatus::ok,
                "reference render");
            for (std::size_t c = 0; c < count; ++c) {
                for (std::size_t i = 0; i < expected[c].size(); ++i) {
                    require(fixture.output[c][i] == expected[c][i] / 10.0,
                            "calibration, channel isolation, sample-offset gain");
                }
            }
            const auto first = fixture.output;
            require(fixture.processor.setProcessing(false) == kResultOk &&
                        fixture.processor.setProcessing(true) == kResultOk,
                    "reset lifecycle");
            require(fixture.run() == kResultOk && fixture.output == first, "deterministic reset");
            // State restore triggers a bias reset even when restored values are unchanged.
            MemoryStream restored;
            state(restored, 0, 0);
            require(fixture.processor.setState(&restored) == kResultOk &&
                        fixture.run() == kResultOk && fixture.output == first,
                    "restoration resets history at block boundary");
            // Repeat with the input on the other channel to check both stereo directions.
            if (channels == 2) {
                std::swap(fixture.input[0], fixture.input[1]);
                (void)fixture.processor.setProcessing(true);
                require(fixture.run() == kResultOk && fixture.output[0] == first[1] &&
                            fixture.output[1] == first[0],
                        "stereo directions independent");
            }
        }
    }
}

void modes_and_bypass() {
    Fixture fixture;
    require(fixture.run() == kResultOk, "fresh offline render");
    const auto fresh = fixture.output;
    for (const auto mode : {vst::kRealtime, vst::kPrefetch}) {
        fixture.start(mode);
        const auto dry_history = ProcessorTestAccess::history(fixture.processor);
        for (int repeat = 0; repeat < 3; ++repeat) {
            fixture.data.processMode = repeat == 1 ? vst::kPrefetch : vst::kRealtime;
            require(fixture.run() == kResultOk && fixture.output == fixture.input &&
                        fixture.render_status() == 0,
                    "realtime/prefetch stays dry");
            require(ProcessorTestAccess::history(fixture.processor) == dry_history,
                    "dry processing never modifies nonlinear history or diagnostics");
        }
        fixture.start(vst::kOffline);
        require(fixture.run() == kResultOk && fixture.output == fresh,
                "re-entering offline starts at deterministic bias");
    }
    fixture.start(vst::kRealtime);
    fixture.data.processMode = vst::kOffline;
    require(fixture.run() != kResultOk && fixture.render_status() == 1,
            "process offline without offline setup rejected");
    fixture.start(vst::kOffline);
    fixture.data.processMode = vst::kRealtime;
    require(fixture.run() != kResultOk && fixture.render_status() == 1,
            "offline setup alone cannot authorize nonlinear processing");
    fixture.start(vst::kOffline);
    fixture.data.processMode = 99;
    require(fixture.run() != kResultOk, "unknown mode rejected");
    fixture.start(vst::kOffline);
    point(fixture.changes, bypass_id, 0, 1);
    point(fixture.changes, bypass_id, 31, 0);
    point(fixture.changes, bypass_id, 100, 1);
    require(fixture.run() == kResultOk, "sample-offset bypass render");
    Fixture reference;
    reference.data.numSamples = 69;
    for (std::size_t i = 0; i < 69; ++i) {
        reference.input[0][i] = fixture.input[0][i + 31];
    }
    require(reference.run() == kResultOk, "fresh bypass-resume reference");
    for (std::size_t i = 0; i < 128; ++i) {
        require(fixture.output[0][i] ==
                    (i < 31 || i >= 100 ? fixture.input[0][i] : reference.output[0][i - 31]),
                "bypass unity and resume at bias");
    }
    fixture.changes.clearQueue();
    fixture.data.numSamples = 0;
    fixture.data.numInputs = fixture.data.numOutputs = 0;
    point(fixture.changes, gain_id, 0, 1);
    require(fixture.run() == kResultOk, "zero-frame parameter flush");
    MemoryStream saved;
    require(fixture.processor.getState(&saved) == kResultOk, "flushed state readable");
    rewind(saved);
    Controller controller;
    (void)controller.initialize(&fixture.host);
    require(controller.setComponentState(&saved) == kResultOk &&
                controller.getParamNormalized(gain_id) == 1,
            "flush persists parameter");
    (void)controller.terminate();
}

void failure_visibility() {
    Fixture fixture;
    fixture.start(vst::kOffline, 48000);
    point(fixture.changes, gain_id, 0, 1);
    bool failed{};
    for (std::size_t block = 0; block < 60 && !failed; ++block) {
        for (std::size_t i = 0; i < 128; ++i) {
            const double seconds = static_cast<double>(block * 128 + i) / 48000;
            const double ramp = std::clamp((seconds - 0.050) / 0.001, 0.0, 1.0);
            const double peak_v = 0.0001 + ramp * (0.5 - 0.0001);
            fixture.input[0][i] = 2 * peak_v * std::sin(2 * std::numbers::pi * 1000 * seconds);
        }
        failed = fixture.run() != kResultOk;
        fixture.changes.clearQueue();
    }
    require(failed && fixture.render_status() == 1,
            "actual default-solver failure visible to host");
    for (const auto& channel : fixture.output) {
        for (const auto sample : channel) {
            require(sample == 0, "entire failed stereo block silenced");
        }
    }
    fixture.input = {};
    require(fixture.run() != kResultOk && fixture.render_status() == 1,
            "failure latches beyond failing block");
    fixture.start(vst::kOffline);
    require(fixture.run() == kResultOk && fixture.render_status() == 0.5,
            "explicit reset clears failure");
    fixture.input[0][17] = std::numeric_limits<double>::quiet_NaN();
    require(fixture.run() != kResultOk && fixture.render_status() == 1,
            "nonfinite input invalidates render");
    fixture.start(vst::kOffline);
    fixture.input = {};
    point(fixture.changes, gain_id, 128, 1);
    require(fixture.run() != kResultOk && fixture.render_status() == 1,
            "out-of-block automation invalidates render");
}

void float_and_silence() {
    Fixture fixture;
    fixture.start(vst::kRealtime);
    (void)fixture.processor.setProcessing(false);
    (void)fixture.processor.setActive(false);
    vst::ProcessSetup setup{vst::kOffline, vst::kSample32, 128, 96000};
    require(fixture.processor.setupProcessing(setup) == kResultOk, "float setup");
    (void)fixture.processor.setActive(true);
    (void)fixture.processor.setProcessing(true);
    std::array<float, 128> input{}, output{};
    std::array<float*, 2> inputs{input.data(), input.data()}, outputs{output.data(), output.data()};
    fixture.bus_in.channelBuffers32 = inputs.data();
    fixture.bus_out.channelBuffers32 = outputs.data();
    fixture.data.symbolicSampleSize = vst::kSample32;
    fixture.data.processMode = vst::kOffline;
    fixture.bus_in.silenceFlags = 3;
    input.fill(0.5F); // silence flags override buffers; zero from bias is exact.
    require(fixture.run() == kResultOk, "float silent processing");
    for (const auto sample : output) {
        require(sample == 0, "silence flags honored");
    }
    fixture.bus_in.silenceFlags = 0;
    input.fill(0.0001F);
    outputs[0] = inputs[0]; // read both channel samples before writing either output
    outputs[1] = output.data();
    require(fixture.run() == kResultOk && std::isfinite(output.back()),
            "float driven in-place processing");
}
} // namespace

int main() {
    lifecycle_and_state();
    calibrated_mapping_and_automation();
    modes_and_bypass();
    failure_visibility();
    float_and_silence();
    std::cout << "VST3 adapter contracts passed (zero observed callback allocations)\n";
}
