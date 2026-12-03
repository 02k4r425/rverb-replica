#include "PluginEditor.h"

static const char* kBoxIds[9] = { "damp_f1", "damp_r1", "damp_f2", "damp_r2", "var", "eq_f1", "eq_g1", "eq_f2", "eq_g2" };
static const char* kFadIds[8] = { "predelay", "time", "size", "diffusion", "early", "rev", "mix", "gain" };
static const int kFadX[8] = { 65, 130, 195, 260, 398, 439, 484, 524 };

RVerbEditor::RVerbEditor(RVerbProcessor& p)
    : juce::AudioProcessorEditor(&p), proc(p), dampG(p), timeG(p), eqG(p)
{
    setLookAndFeel(&laf);
    setSize(632, 292);

    for (int i = 0; i < 9; ++i)
    {
        auto& s = boxes[i];
        s.setSliderStyle(juce::Slider::RotaryVerticalDrag);
        s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        s.setMouseDragSensitivity(300);
        addAndMakeVisible(s);
        sa.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, kBoxIds[i], s));
    }
    for (int i = 0; i < 8; ++i)
    {
        auto& s = faders[i];
        s.setSliderStyle(juce::Slider::LinearVertical);
        s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible(s);
        sa.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, kFadIds[i], s));
    }
    typeBox.addItemList(juce::StringArray{ "Hall 1", "Hall 2", "Room", "Plate", "Chamber", "Church" }, 1);
    addAndMakeVisible(typeBox);
    typeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, "type", typeBox);

    decayBtn.setClickingTogglesState(true);
    addAndMakeVisible(decayBtn);
    decayAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(proc.apvts, "expo", decayBtn);

    addAndMakeVisible(dampG);
    addAndMakeVisible(timeG);
    addAndMakeVisible(eqG);
    startTimerHz(30);
}

RVerbEditor::~RVerbEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void RVerbEditor::resized()
{
    boxes[0].setBounds(43, 27, 38, 18);
    boxes[1].setBounds(87, 27, 27, 18);
    boxes[2].setBounds(117, 27, 38, 18);
    boxes[3].setBounds(160, 27, 28, 18);
    boxes[4].setBounds(369, 27, 38, 18);
    boxes[5].setBounds(441, 27, 38, 18);
    boxes[6].setBounds(483, 27, 28, 18);
    boxes[7].setBounds(515, 27, 38, 18);
    boxes[8].setBounds(556, 27, 30, 18);
    typeBox.setBounds(238, 27, 100, 18);

    dampG.setBounds(44, 50, 142, 76);
    timeG.setBounds(191, 50, 247, 76);
    eqG.setBounds(442, 50, 143, 76);

    for (int i = 0; i < 8; ++i)
        faders[i].setBounds(kFadX[i] - 22, 158, 44, 76);
    decayBtn.setBounds(292, 160, 62, 20);
}

void RVerbEditor::paint(juce::Graphics& g)
{
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff0d2147), 0.f, 0.f,
                                           juce::Colour(0xff071228), 0.f, (float)getHeight(), false));
    g.fillAll();
    g.setColour(juce::Colour(0xff8aa3c8));
    g.drawRect(6, 6, getWidth() - 12, 262, 1);

    g.setColour(juce::Colour(0xff7b8fb0));
    g.drawRect(38, 134, 317, 102, 1);

    auto lbl = [&](const char* t, int cx, int y, int w)
    {
        g.drawText(t, juce::Rectangle<int>(cx - w / 2, y, w, 14), juce::Justification::centred);
    };
    g.setColour(juce::Colours::white);
    g.setFont(11.f);
    lbl("Freq", 62, 12, 40);  lbl("Ratio", 100, 12, 40); lbl("Freq", 136, 12, 40); lbl("Ratio", 174, 12, 40);
    lbl("Reverb type", 288, 12, 100); lbl("Decorrelation", 388, 12, 90);
    lbl("Freq", 460, 12, 40); lbl("Gain", 497, 12, 40); lbl("Freq", 534, 12, 40); lbl("Gain", 571, 12, 40);
    lbl("Predelay", 65, 140, 60); lbl("Time", 130, 140, 60); lbl("Size", 195, 140, 60); lbl("Diffusion", 260, 140, 60);
    lbl("Decay", 323, 140, 60);
    lbl("Early ref.", 398, 140, 46); lbl("Reverb", 439, 140, 40); lbl("Wet/dry", 484, 140, 44); lbl("Gain", 524, 140, 40);
    lbl("Reverb properties", 195, 250, 200);
    lbl("Reverb levels", 470, 250, 200);

    // meters
    const float lv[2] = { lvlL, lvlR };
    const float hd[2] = { holdL, holdR };
    const int mx[2] = { 563, 583 };
    for (int i = 0; i < 2; ++i)
    {
        juce::Rectangle<float> bar((float)mx[i] - 2.f, 143.f, 4.f, 88.f);
        g.setColour(juce::Colour(0xff0a1020));
        g.fillRect(bar);
        g.setColour(juce::Colour(0xff6c7c96));
        g.drawRect(bar, 1.f);
        float frac = juce::jlimit(0.f, 1.f, (lv[i] + 60.f) / 60.f);
        g.setColour(lv[i] > -1.f ? juce::Colours::red : (lv[i] > -12.f ? juce::Colour(0xffffa530) : juce::Colour(0xff40d060)));
        g.fillRect(bar.getX(), bar.getBottom() - bar.getHeight() * frac, bar.getWidth(), bar.getHeight() * frac);
        g.setColour(juce::Colours::white);
        g.setFont(11.f);
        g.drawText(hd[i] < -90.f ? juce::String("-inf") : juce::String(hd[i], 1),
                   juce::Rectangle<int>(i == 0 ? 538 : 571, 236, 36, 14), juce::Justification::centred);
    }
    const bool clip = holdL > -0.5f || holdR > -0.5f;
    g.setColour(clip ? juce::Colours::red : juce::Colour(0xff5a0a0a));
    g.fillEllipse(568.f, 135.f, 9.f, 9.f);

    // bottom bar
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff9aa0ac), 0.f, 268.f,
                                           juce::Colour(0xff4a505c), 0.f, 292.f, false));
    g.fillRect(0, 268, getWidth(), 24);
    g.setColour(juce::Colours::white);
    g.setFont(14.f);
    g.setFont(g.getCurrentFont().italicised());
    g.drawText("Renaissance Reverberator (replica)", juce::Rectangle<int>(getWidth() - 280, 270, 270, 20),
               juce::Justification::centredRight);
}

void RVerbEditor::mouseDown(const juce::MouseEvent& e)
{
    if (e.x > 535 && e.y > 130 && e.y < 255) holdL = holdR = -100.f;
}

void RVerbEditor::timerCallback()
{
    auto toDb = [](float v) { return 20.f * std::log10(std::max(v, 1.0e-6f)); };
    float dl = toDb(proc.peakL.exchange(0.f));
    float dr = toDb(proc.peakR.exchange(0.f));
    lvlL = std::max(dl, lvlL - 2.f);
    lvlR = std::max(dr, lvlR - 2.f);
    holdL = std::max(holdL, dl);
    holdR = std::max(holdR, dr);
    decayBtn.setButtonText(decayBtn.getToggleState() ? "Exponential" : "Linear");
    dampG.repaint();
    eqG.repaint();
    timeG.repaint();
    repaint(530, 130, 100, 130);
}
