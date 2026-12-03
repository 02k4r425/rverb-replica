#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <vector>
#include <cmath>
#include <algorithm>

namespace RV
{
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    float process(float x)
    {
        float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    // RBJ shelving filter, gain is linear amplitude
    void setShelf(bool high, double sr, double f, double gain)
    {
        if (std::abs(gain - 1.0) < 1e-4) { b0 = 1; b1 = b2 = a1 = a2 = 0; return; }
        f = juce::jlimit(10.0, sr * 0.45, f);
        const double A = std::sqrt(gain);
        const double w = 2.0 * juce::MathConstants<double>::pi * f / sr;
        const double c = std::cos(w), s = std::sin(w);
        const double al = s / std::sqrt(2.0);
        const double t = 2.0 * std::sqrt(A) * al;
        double B0, B1, B2, A0, A1, A2;
        if (!high)
        {
            B0 = A * ((A + 1) - (A - 1) * c + t);
            B1 = 2 * A * ((A - 1) - (A + 1) * c);
            B2 = A * ((A + 1) - (A - 1) * c - t);
            A0 = (A + 1) + (A - 1) * c + t;
            A1 = -2 * ((A - 1) + (A + 1) * c);
            A2 = (A + 1) + (A - 1) * c - t;
        }
        else
        {
            B0 = A * ((A + 1) + (A - 1) * c + t);
            B1 = -2 * A * ((A - 1) + (A + 1) * c);
            B2 = A * ((A + 1) + (A - 1) * c - t);
            A0 = (A + 1) - (A - 1) * c + t;
            A1 = 2 * ((A - 1) - (A + 1) * c);
            A2 = (A + 1) - (A - 1) * c - t;
        }
        b0 = (float)(B0 / A0); b1 = (float)(B1 / A0); b2 = (float)(B2 / A0);
        a1 = (float)(A1 / A0); a2 = (float)(A2 / A0);
    }
};

struct Delay
{
    std::vector<float> buf;
    int mask = 0, w = 0;
    void init(int pow2) { buf.assign((size_t)pow2, 0.f); mask = pow2 - 1; w = 0; }
    void write(float x) { buf[(size_t)w] = x; w = (w + 1) & mask; }
    float read(int d) const { return buf[(size_t)((w - d) & mask)]; }
};

struct Allpass
{
    Delay d; int n = 1; float g = 0.f;
    void init(int len) { d.init(4096); n = std::min(len, 4000); }
    float process(float x)
    {
        if (g < 1e-4f) return x;
        float z = d.read(n);
        float v = x - g * z;
        d.write(v);
        return z + g * v;
    }
};
} // namespace RV

class RVerbProcessor : public juce::AudioProcessor
{
public:
    RVerbProcessor();
    ~RVerbProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "RVerb Replica"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> peakL{ 0.f }, peakR{ 0.f };

    static constexpr float kSizeMul[6] = { 1.0f, 1.35f, 0.45f, 0.6f, 0.7f, 1.8f };
    static constexpr float kErMax[6]   = { 80.f, 100.f, 35.f, 25.f, 50.f, 120.f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateParams();

    std::atomic<float> *pF1, *pR1, *pF2, *pR2, *pType, *pVar, *pEqF1, *pEqG1, *pEqF2, *pEqG2,
        *pPre, *pTime, *pSize, *pDiff, *pExp, *pEarly, *pRev, *pMix, *pGain;

    double sr = 44100.0;
    RV::Delay dl[8], pd[2], er[2];
    RV::Allpass ap[2][3];
    RV::Biquad loS[8], hiS[8], eqLo[2], eqHi[2];
    int len[8] = {};
    float lg[8] = {};
    int erT[2][12] = {};
    float erG[2][12] = {};
    int pdS = 0;
    float erGain = 0, revGain = 1, wetG = 1, dryG = 0, outG = 1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RVerbProcessor)
};
