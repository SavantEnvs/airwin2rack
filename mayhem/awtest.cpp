// Known-answer test for a few Airwindows effects: prints parameter metadata and processed samples
// (deterministic sine input) so mayhem/test.sh can diff against mayhem/golden.txt.
#include "../src/autogen_airwin/Density.h"
#include "../src/autogen_airwin/Drive.h"
#include "../src/autogen_airwin/Slew.h"
#include "../src/autogen_airwin/Mojo.h"

#include <cmath>
#include <cstdio>
#include <memory>

template <typename T> static void run(const char *name, int nparams)
{
    T fx(0);
    fx.setSampleRate(44100.f);
    std::printf("effect %s\n", name);
    for (int i = 0; i < nparams; ++i)
    {
        char n[64] = "", d[64] = "";
        fx.setParameter(i, 0.25f + 0.5f * (i % 2));
        fx.getParameterName(i, n);
        fx.getParameterDisplay(i, d);
        std::printf("  param %d %s = %s\n", i, n, d);
    }
    constexpr int N = 256;
    float inL[N], inR[N], oL[N], oR[N];
    for (int i = 0; i < N; ++i)
    {
        inL[i] = 0.6f * std::sin(i * 0.17f);
        inR[i] = 0.4f * std::sin(i * 0.31f + 1.f);
    }
    float *in[2] = {inL, inR}, *out[2] = {oL, oR};
    fx.processReplacing(in, out, N);
    for (int i = 200; i < 206; ++i)
        std::printf("  out[%d] %.4f %.4f\n", i, oL[i], oR[i]);
}

int main()
{
    run<airwinconsolidated::Density::Density>("Density", airwinconsolidated::Density::kNumParameters);
    run<airwinconsolidated::Drive::Drive>("Drive", airwinconsolidated::Drive::kNumParameters);
    run<airwinconsolidated::Slew::Slew>("Slew", airwinconsolidated::Slew::kNumParameters);
    run<airwinconsolidated::Mojo::Mojo>("Mojo", airwinconsolidated::Mojo::kNumParameters);
    return 0;
}
