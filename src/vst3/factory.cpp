#include "adapter.hpp"
#include "public.sdk/source/main/pluginfactory.h"

using namespace Steinberg;
using namespace Steinberg::Vst;
using namespace amber_signal::vst3;

bool InitModule() { return true; }
bool DeinitModule() { return true; }

BEGIN_FACTORY_DEF("Amber Signal", "https://github.com/kazeed/amber-signal", "")
DEF_CLASS2(INLINE_UID_FROM_FUID(processor_id), PClassInfo::kManyInstances, kVstAudioEffectClass,
           "Amber Signal NV Offline", 0, "Fx|OnlyOfflineProcess", "0.1.0", kVstVersionString,
           Processor::create)
DEF_CLASS2(INLINE_UID_FROM_FUID(controller_id), PClassInfo::kManyInstances,
           kVstComponentControllerClass, "Amber Signal NV Controller", 0, "", "0.1.0",
           kVstVersionString, Controller::create)
END_FACTORY
