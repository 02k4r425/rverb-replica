#include "PluginProcessor.h"
#include "PluginEditor.h"

static juce::NormalisableRange<float> logRange(float lo, float hi)
{
    return juce::NormalisableRange<float>(lo, hi,
        [](float s, float e, float v) { return s * std::pow(e / s, v); },
        [](float s, float e, float v) { v = juce::jlimit(s, e, v); return std::log(v / s) / std::log(e / s); },
        [](float s, float e, float v) { return juce::jlimit(s, e, v); });
}

static float dbToGain(float db) { return db <= -59.9f ? 0.f : std::pow(10.f, db / 20.f); }

juce::AudioProcessorValueTreeState::ParameterLayout RVerbProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout L;
    auto F = [&L](const char* id, const char* name, juce::NormalisableRange<float> r, float def, int dp, juce::String prefix)
    {
        L.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ id, 1 }, name, r, def,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction(
                [dp, prefix](float v, int) { return prefix + juce::String(v, dp); })));
    };
    F("damp_f1", "Damping Freq 1", logRange(16.f, 16000.f), 492.f, 0, "");
    F("damp_r1", "Damping Ratio 1", juce::NormalisableRange<float>(0.10f, 2.0f, 0.01f), 1.0f, 2, "");
    F("damp_f2", "Damping Freq 2", logRange(16.f, 16000.f), 2008.f, 0, "");
    F("damp_r2", "Damping Ratio 2", juce::NormalisableRange<float>(0.10f, 2.0f, 0.01f), 0.6f, 2, "");
    L.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ "type", 1 }, "Reverb type",
        juce::StringArray{ "Hall 1", "Hall 2", "Room", "Plate", "Chamber", "Church" }, 0));
    F("var", "Decorrelation", juce::NormalisableRange<float>(0.f, 100.f, 1.f), 0.f, 0, "Var: ");
    F("eq_f1", "EQ Freq 1", logRange(16.f, 16000.f), 156.f, 0, "");
    F("eq_g1", "EQ Gain 1", juce::NormalisableRange<float>(-20.f, 20.f, 0.1f), 0.f, 1, "");
    F("eq_f2", "EQ Freq 2", logRange(16.f, 16000.f), 5723.f, 0, "");
    F("eq_g2", "EQ Gain 2", juce::NormalisableRange<float>(-20.f, 20.f, 0.1f), -10.7f, 1, "");
    F("predelay", "Predelay", juce::NormalisableRange<float>(0.f, 250.f, 0.1f), 0.f, 1, "");
    F("time", "Time", juce::NormalisableRange<float>(0.1f, 20.f, 0.01f, 0.4f), 2.4f, 2, "");
    F("size", "Size", juce::NormalisableRange<float>(10.f, 200.f, 0.1f), 100.f, 1, "");
    F("diffusion", "Diffusion", juce::NormalisableRange<float>(0.f, 100.f, 0.1f), 0.f, 1, "");
    L.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ "expo", 1 }, "Decay exponential", false));
    F("early", "Early ref", juce::NormalisableRange<float>(-60.f, 6.f, 0.1f), -2.f, 1, "");
    F("rev", "Reverb", juce::NormalisableRange<float>(-60.f, 6.f, 0.1f), 0.f, 1, "");
    F("mix", "Wet/dry", juce::NormalisableRange<float>(0.f, 100.f, 1.f), 100.f, 0, "");
    F("gain", "Gain", juce::NormalisableRange<float>(-24.f, 24.f, 0.1f), 0.f, 1, "");
    return L;
}

RVerbProcessor::RVerbProcessor()
    : juce::AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "STATE", createLayout())
{
    auto g = [this](const char* id) { return apvts.getRawParameterValue(id); };
    pF1 = g("damp_f1"); pR1 = g("damp_r1"); pF2 = g("damp_f2"); pR2 = g("damp_r2");
    pType = g("type"); pVar = g("var");
    pEqF1 = g("eq_f1"); pEqG1 = g("eq_g1"); pEqF2 = g("eq_f2"); pEqG2 = g("eq_g2");
    pPre = g("predelay"); pTime = g("time"); pSize = g("size"); pDiff = g("diffusion"); pExp = g("expo");
    pEarly = g("early"); pRev = g("rev"); pMix = g("mix"); pGain = g("gain");
}

bool RVerbProcessor::isBusesLayoutSupported(const BusesLayout& l) const
{
    auto in = l.getMainInputChannelSet();
    auto out = l.getMainOutputChannelSet();
    return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void RVerbProcessor::prepareToPlay(double sampleRate, int)
{
    sr = sampleRate;
    for (auto& d : dl) d.init(1 << 16);
    for (int c = 0; c < 2; ++c)
    {
        pd[c].init(1 << 17);
        er[c].init(1 << 16);
        static const int apLen[3] = { 142, 107, 379 };
        for (int k = 0; k < 3; ++k) ap[c][k].init((int)(apLen[k] * sr / 44100.0));
        eqLo[c].reset(); eqHi[c].reset();
    }
    for (auto& f : loS) f.reset();
    for (auto& f : hiS) f.reset();
}

void RVerbProcessor::updateParams()
{
    const int type = juce::jlimit(0, 5, (int)pType->load());
    const float size = pSize->load() / 100.f;
    const float srScale = (float)(sr / 44100.0);
    const float T = pTime->load() * (pExp->load() > 0.5f ? 0.75f : 1.f);
    const float var = pVar->load() / 100.f;
    static const int base[8] = { 1117, 1327, 1559, 1787, 2011, 2237, 2477, 2713 };
    const float r1 = pR1->load(), r2 = pR2->load();
    for (int k = 0; k < 8; ++k)
    {
        float m = 1.f + var * 0.15f * std::sin((float)k * 2.3f + 1.f);
        len[k] = juce::jlimit(16, 60000, (int)(base[k] * srScale * size * kSizeMul[type] * m));
        float g = std::pow(10.f, -3.f * (float)len[k] / ((float)sr * T));
        lg[k] = g;
        loS[k].setShelf(false, sr, pF1->load(), std::pow(g, 1.f / r1 - 1.f));
        hiS[k].setShelf(true, sr, pF2->load(), std::pow(g, 1.f / r2 - 1.f));
    }
    const float apG = 0.7f * pDiff->load() / 100.f;
    for (int c = 0; c < 2; ++c)
    {
        for (int k = 0; k < 3; ++k) ap[c][k].g = apG;
        for (int k = 0; k < 12; ++k)
        {
            float u = (float)(k + 1) / 12.f;
            float ms = kErMax[type] * size * std::pow(u, 1.4f) * (1.f + 0.08f * std::sin((float)k * 12.9898f + (float)c * 4.1f));
            erT[c][k] = juce::jlimit(1, 65000, (int)(ms * 0.001f * (float)sr));
            erG[c][k] = (((k + c) & 1) ? -1.f : 1.f) * 0.6f * std::pow(0.87f, (float)k);
        }
        eqLo[c].setShelf(false, sr, pEqF1->load(), std::pow(10.0, pEqG1->load() / 20.0));
        eqHi[c].setShelf(true, sr, pEqF2->load(), std::pow(10.0, pEqG2->load() / 20.0));
    }
    pdS = juce::jlimit(0, (1 << 17) - 2, (int)(pPre->load() * 0.001 * sr));
    erGain = dbToGain(pEarly->load());
    revGain = dbToGain(pRev->load());
    wetG = pMix->load() / 100.f;
    dryG = 1.f - wetG;
    outG = std::pow(10.f, pGain->load() / 20.f);
}

void RVerbProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() == 0) return;
    updateParams();

    float* l = buffer.getWritePointer(0);
    float* r = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    float pkL = 0.f, pkR = 0.f;

    for (int i = 0; i < n; ++i)
    {
        const float inL = l[i];
        const float inR = r ? r[i] : inL;
        const float xs[2] = { inL, inR };
        float early[2], aIn[2];

        for (int c = 0; c < 2; ++c)
        {
            float x = xs[c];
            float xp = pdS > 0 ? pd[c].read(pdS) : x;
            pd[c].write(x);
            er[c].write(xp);
            float e = 0.f;
            for (int k = 0; k < 12; ++k) e += erG[c][k] * er[c].read(erT[c][k] + 1);
            early[c] = e;
            float a = xp;
            for (int k = 0; k < 3; ++k) a = ap[c][k].process(a);
            aIn[c] = a;
        }

        float o[8];
        float lateL = 0.f, lateR = 0.f;
        for (int k = 0; k < 8; ++k)
        {
            float v = dl[k].read(len[k]);
            v = loS[k].process(hiS[k].process(v)) * lg[k];
            o[k] = v;
            if (k & 1) lateR += v; else lateL += v;
        }
        float h[8];
        for (int k = 0; k < 8; ++k) h[k] = o[k];
        for (int s = 1; s < 8; s <<= 1)
            for (int j = 0; j < 8; j += 2 * s)
                for (int m = j; m < j + s; ++m)
                {
                    float a = h[m], b = h[m + s];
                    h[m] = a + b; h[m + s] = a - b;
                }
        for (int k = 0; k < 8; ++k)
            dl[k].write(h[k] * 0.35355339f + aIn[k & 1] * 0.5f);

        float wL = early[0] * erGain + lateL * 0.5f * revGain;
        float wR = early[1] * erGain + lateR * 0.5f * revGain;
        wL = eqHi[0].process(eqLo[0].process(wL));
        wR = eqHi[1].process(eqLo[1].process(wR));

        float oL = (inL * dryG + wL * wetG) * outG;
        float oR = (inR * dryG + wR * wetG) * outG;
        l[i] = oL;
        if (r) r[i] = oR;
        pkL = std::max(pkL, std::abs(oL));
        pkR = std::max(pkR, std::abs(r ? oR : oL));
    }
    peakL.store(std::max(peakL.load(), pkL));
    peakR.store(std::max(peakR.load(), pkR));
}

juce::AudioProcessorEditor* RVerbProcessor::createEditor() { return new RVerbEditor(*this); }

void RVerbProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, dest);
}

void RVerbProcessor::setStateInformation(const void* data, int size)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, size));
    if (xml && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RVerbProcessor(); }
