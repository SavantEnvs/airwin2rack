// Fuzz harness: plugin state restore, AWConsolidatedAudioProcessor::setStateInformation
// (src-juce/AWConsolidatedProcessor.cpp).
//
// The processor needs the whole JUCE audio-processor/GUI stack to construct, so this harness runs the
// same statements over the same JUCE parser (juce_core, built instrumented from JUCE 8.0.18-security).
// The input is the host's state blob: AudioProcessor::getXmlFromBinary's framing (magic 0x21324356,
// u32 length, UTF-8 XML; juce_audio_processors/processors/juce_AudioProcessor.cpp), then the
// "awconsolidated" element: currentProcessorName selects an effect from AirwinRegistry, awp_<i> set its
// parameters (AudioParameterFloat clamps to 0..1), inlev/outlev/monoBehaviour are read as numbers.
// A blob without the magic is not a state blob a host could hand over: rejected with -1.
#include "AirwinRegistry.h"

#include <juce_core/juce_core.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    // getXmlFromBinary
    if (size <= 8 || juce::ByteOrder::littleEndianInt(data) != 0x21324356)
        return -1;
    auto stringLength = (int)juce::ByteOrder::littleEndianInt(data + 4);
    if (stringLength <= 0)
        return -1;
    std::unique_ptr<juce::XmlElement> xmlState(juce::parseXML(
        juce::String::fromUTF8((const char *)data + 8, std::min((int)size - 8, stringLength))));
    if (!xmlState)
        return 0;

    // --- setStateInformation ---
    if (xmlState->hasTagName("awconsolidated"))
    {
        auto effectName = xmlState->getStringAttribute("currentProcessorName");
        auto it = AirwinRegistry::nameToIndex.find(effectName.toStdString());
        if (it != AirwinRegistry::nameToIndex.end())
        {
            const auto &reg = AirwinRegistry::registry[it->second];
            // the host has set the rate before the effect is created (AWConsolidatedProcessor.cpp:188)
            AirwinConsolidatedBase::defaultSampleRate = 48000.f;
            auto fx = reg.generator();
            for (int i = 0; i < reg.nParams; ++i)
            {
                auto nm = juce::String("awp_") + std::to_string(i);
                double v = xmlState->getDoubleAttribute(nm);
                fx->setParameter(i, (float)juce::jlimit(0.0, 1.0, v));
            }
        }
        (void)xmlState->getDoubleAttribute("inlev", 0.5);
        (void)xmlState->getDoubleAttribute("outlev", 0.5);
        (void)xmlState->getIntAttribute("monoBehaviour");
    }
    return 0;
}
