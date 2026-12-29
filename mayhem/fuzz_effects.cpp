// Fuzz harness: AirwinRegistry -> effect DSP (setParameter / processReplacing / processDoubleReplacing)
// and the parameter display / text-to-value functions of every registered Airwindows effect.
//
// Input layout: u16 effect selector | u32 sample-rate selector | u8 frames | 8 x u8 params (0..255 -> 0..1)
//               | u8 text length | text | remaining bytes = raw float samples (cycled to fill the buffers).
#include "AirwinRegistry.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    constexpr size_t kHeader = 2 + 4 + 1 + 8 + 1;
    if (size < kHeader || AirwinRegistry::registry.empty())
        return -1;

    uint16_t sel;
    uint32_t srSel;
    std::memcpy(&sel, data, 2);
    std::memcpy(&srSel, data + 2, 4);
    const int frames = 1 + data[6];
    const uint8_t *pv = data + 7;
    const size_t textLen = data[15];
    const uint8_t *rest = data + kHeader;
    size_t restLen = size - kHeader;

    // AirwinConsolidatedBase::getSampleRate() asserts sampleRate > 2000 (airwin_consolidated_base.h), and
    // some constructors (Hype, ...) call it. Every host sets AirwinConsolidatedBase::defaultSampleRate before
    // it creates an effect (src-juce/AWConsolidatedProcessor.cpp:20 and :188, src-rack/Module.cpp:128), so
    // the selector is mapped onto the valid 2001..192000 Hz range and set the same way before generator().
    const float sampleRate = 2001.f + (float)(srSel % 190000u);
    AirwinConsolidatedBase::defaultSampleRate = sampleRate;

    const auto &reg = AirwinRegistry::registry[sel % AirwinRegistry::registry.size()];
    auto fx = reg.generator();
    if (!fx)
        return -1;
    fx->setSampleRate(sampleRate);

    // Parameters are normalised 0..1 in the VST contract used by every effect.
    for (int i = 0; i < reg.nParams; ++i)
        fx->setParameter(i, pv[i % 8] / 255.0f);

    size_t tl = std::min(textLen, restLen);
    std::string text((const char *)rest, tl);
    rest += tl;
    restLen -= tl;

    std::vector<float> inF[2], outF[2];
    std::vector<double> inD[2], outD[2];
    for (int c = 0; c < 2; ++c)
    {
        inF[c].resize(frames);
        outF[c].resize(frames);
        inD[c].resize(frames);
        outD[c].resize(frames);
        for (int i = 0; i < frames; ++i)
        {
            float f = 0.f;
            size_t nfl = restLen / sizeof(float);
            if (nfl)
                std::memcpy(&f, rest + ((i * 2 + c) % nfl) * sizeof(float), sizeof(float));
            inF[c][i] = f;
            inD[c][i] = (double)f;
        }
    }
    float *pin[2] = {inF[0].data(), inF[1].data()};
    float *pout[2] = {outF[0].data(), outF[1].data()};
    fx->processReplacing(pin, pout, frames);

    double *dpin[2] = {inD[0].data(), inD[1].data()};
    double *dpout[2] = {outD[0].data(), outD[1].data()};
    fx->processDoubleReplacing(dpin, dpout, frames);

    for (int i = 0; i < reg.nParams; ++i)
    {
        char buf[256];
        fx->getParameterName(i, buf);
        fx->getParameterLabel(i, buf);
        fx->getParameterDisplay(i, buf);
        (void)fx->getParameter(i);
        if (fx->canConvertParameterTextToValue(i))
        {
            float v;
            fx->parameterTextToValue(i, text.c_str(), v);
        }
    }
    return 0;
}
