#pragma once
#include "PluginProcessor.h"
#include <cmath>

// ---------------------------------------------------------------- look & feel
struct RVLook : public juce::LookAndFeel_V4
{
    RVLook()
    {
        const juce::Colour orange(0xffffa530), border(0xffe68a00), dark(0xff2a1800);
        setColour(juce::ComboBox::backgroundColourId, dark);
        setColour(juce::ComboBox::textColourId, orange);
        setColour(juce::ComboBox::outlineColourId, border);
        setColour(juce::ComboBox::arrowColourId, orange);
        setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff1a1000));
        setColour(juce::PopupMenu::textColourId, orange);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xff6a4000));
        setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour(juce::TextButton::buttonColourId, juce::Colour(0xff161616));
        setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff161616));
        setColour(juce::TextButton::textColourOffId, juce::Colours::white);
        setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    }

    int getSliderThumbRadius(juce::Slider&) override { return 9; }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                          float minPos, float maxPos, const juce::Slider::SliderStyle style,
                          juce::Slider& slider) override
    {
        if (style != juce::Slider::LinearVertical)
        {
            juce::LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, minPos, maxPos, style, slider);
            return;
        }
        const float cx = (float)x + (float)width * 0.5f;
        juce::Rectangle<float> groove(cx - 2.5f, (float)y + 4.f, 5.f, (float)height - 8.f);
        g.setColour(juce::Colour(0xff0a1020));
        g.fillRoundedRectangle(groove, 2.f);
        g.setColour(juce::Colour(0xff6c7c96));
        g.drawRoundedRectangle(groove, 2.f, 1.f);

        juce::Rectangle<float> t(cx - 19.f, sliderPos - 9.f, 38.f, 18.f);
        g.setColour(juce::Colour(0xff161616));
        g.fillRect(t);
        g.setColour(juce::Colour(0xffc0c0c0));
        g.drawRect(t, 1.5f);
        g.setColour(juce::Colours::white);
        g.setFont(12.f);
        g.drawText(slider.getTextFromValue(slider.getValue()), t.toNearestInt(), juce::Justification::centred);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height, float,
                          float, float, juce::Slider& slider) override
    {
        auto r = juce::Rectangle<float>((float)x, (float)y, (float)width, (float)height).reduced(0.5f);
        g.setColour(juce::Colour(0xff2a1800));
        g.fillRect(r);
        g.setColour(juce::Colour(0xffe68a00));
        g.drawRect(r, 1.f);
        g.setColour(juce::Colour(0xffffa530));
        g.setFont(12.f);
        g.drawText(slider.getTextFromValue(slider.getValue()), r.toNearestInt(), juce::Justification::centred);
    }
};

// ---------------------------------------------------------------- graphs
class HandleGraph : public juce::Component
{
public:
    HandleGraph(RVerbProcessor& p, const juce::String& t, const char* x1, const char* y1,
                const char* x2, const char* y2, bool diamonds)
        : title(t), dia(diamonds)
    {
        px[0] = p.apvts.getParameter(x1); py[0] = p.apvts.getParameter(y1);
        px[1] = p.apvts.getParameter(x2); py[1] = p.apvts.getParameter(y2);
    }

    void paint(juce::Graphics& g) override
    {
        auto a = area();
        g.setColour(juce::Colour(0xff040a18));
        g.fillRect(a);
        drawCurve(g, a);
        g.setColour(juce::Colour(0xff6ea8ff));
        g.setFont(11.f);
        g.drawText(title, a.toNearestInt().reduced(4, 2), juce::Justification::topLeft);

        static const char* ax[6] = { "16", "62", "250", "1k", "4k", "16k" };
        g.setColour(juce::Colours::white);
        g.setFont(10.f);
        for (int i = 0; i < 6; ++i)
        {
            float x = a.getX() + a.getWidth() * (float)i / 5.f;
            juce::Rectangle<float> r(x - 14.f, a.getBottom() + 1.f, 28.f, 12.f);
            auto just = juce::Justification::centred;
            if (i == 0) { r.setX(a.getX()); just = juce::Justification::left; }
            if (i == 5) { r.setX(a.getRight() - 28.f); just = juce::Justification::right; }
            g.drawText(ax[i], r.toNearestInt(), just);
        }
        for (int i = 0; i < 2; ++i) drawHandle(g, i);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        drag = -1;
        float best = 16.f;
        for (int i = 0; i < 2; ++i)
        {
            float d = handlePos(i).getDistanceFrom(e.position);
            if (d < best) { best = d; drag = i; }
        }
        if (drag >= 0) { px[drag]->beginChangeGesture(); py[drag]->beginChangeGesture(); }
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (drag < 0) return;
        auto a = area();
        px[drag]->setValueNotifyingHost(juce::jlimit(0.f, 1.f, (e.position.x - a.getX()) / a.getWidth()));
        py[drag]->setValueNotifyingHost(juce::jlimit(0.f, 1.f, 1.f - (e.position.y - a.getY()) / a.getHeight()));
    }
    void mouseUp(const juce::MouseEvent&) override
    {
        if (drag >= 0) { px[drag]->endChangeGesture(); py[drag]->endChangeGesture(); drag = -1; }
    }

protected:
    virtual void drawCurve(juce::Graphics&, juce::Rectangle<float>) = 0;
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().withTrimmedBottom(14.f); }
    static float real(juce::RangedAudioParameter* p) { return p->convertFrom0to1(p->getValue()); }

    juce::Point<float> handlePos(int i) const
    {
        auto a = area();
        return { a.getX() + px[i]->getValue() * a.getWidth(), a.getY() + (1.f - py[i]->getValue()) * a.getHeight() };
    }
    void drawHandle(juce::Graphics& g, int i)
    {
        auto p = handlePos(i);
        if (dia)
        {
            juce::Path d;
            d.startNewSubPath(p.x, p.y - 5.f); d.lineTo(p.x + 5.f, p.y);
            d.lineTo(p.x, p.y + 5.f); d.lineTo(p.x - 5.f, p.y); d.closeSubPath();
            g.setColour(i == 0 ? juce::Colour(0xffff9a1f) : juce::Colour(0xff35e0d0));
            g.fillPath(d);
        }
        else
        {
            g.setColour(juce::Colours::white);
            g.drawEllipse(p.x - 5.f, p.y - 5.f, 10.f, 10.f, 1.2f);
            g.drawLine(p.x - 8.f, p.y, p.x + 8.f, p.y, 1.f);
            g.drawLine(p.x, p.y - 8.f, p.x, p.y + 8.f, 1.f);
        }
    }

    juce::RangedAudioParameter* px[2];
    juce::RangedAudioParameter* py[2];
    juce::String title;
    bool dia;
    int drag = -1;
};

class DampGraph : public HandleGraph
{
public:
    explicit DampGraph(RVerbProcessor& p)
        : HandleGraph(p, "Reverb Damping (Hz)", "damp_f1", "damp_r1", "damp_f2", "damp_r2", false) {}
protected:
    void drawCurve(juce::Graphics& g, juce::Rectangle<float> a) override
    {
        const float f1 = real(px[0]), r1 = real(py[0]), f2 = real(px[1]), r2 = real(py[1]);
        auto ratioAt = [&](float f)
        {
            if (f2 <= f1 * 1.001f) return f < f1 ? r1 : r2;
            if (f <= f1) return r1;
            if (f >= f2) return r2;
            float t = std::log(f / f1) / std::log(f2 / f1);
            t = t * t * (3.f - 2.f * t);
            return r1 + (r2 - r1) * t;
        };
        juce::Path fill, line;
        fill.startNewSubPath(a.getX(), a.getBottom());
        for (float x = 0.f; x <= a.getWidth(); x += 2.f)
        {
            float f = 16.f * std::pow(1000.f, x / a.getWidth());
            float r = ratioAt(f);
            float y = a.getY() + (1.f - juce::jlimit(0.f, 1.f, (r - 0.1f) / 1.9f)) * a.getHeight();
            fill.lineTo(a.getX() + x, y);
            if (x == 0.f) line.startNewSubPath(a.getX() + x, y); else line.lineTo(a.getX() + x, y);
        }
        fill.lineTo(a.getRight(), a.getBottom());
        fill.closeSubPath();
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff2a6cc0), 0.f, a.getY(),
                                               juce::Colour(0xff08224a), 0.f, a.getBottom(), false));
        g.fillPath(fill);
        g.setColour(juce::Colour(0xff6ea8ff));
        g.strokePath(line, juce::PathStrokeType(1.2f));
    }
};

class EqGraph : public HandleGraph
{
public:
    explicit EqGraph(RVerbProcessor& p)
        : HandleGraph(p, "Reverb Eq (Hz)", "eq_f1", "eq_g1", "eq_f2", "eq_g2", true) {}
protected:
    void drawCurve(juce::Graphics& g, juce::Rectangle<float> a) override
    {
        const float f1 = real(px[0]), g1 = real(py[0]), f2 = real(px[1]), g2 = real(py[1]);
        g.setColour(juce::Colour(0xff1c3a66));
        g.drawHorizontalLine((int)(a.getY() + a.getHeight() * 0.5f), a.getX(), a.getRight());
        auto sig = [](float v) { return 1.f / (1.f + std::exp(-v)); };
        juce::Path line;
        for (float x = 0.f; x <= a.getWidth(); x += 2.f)
        {
            float f = 16.f * std::pow(1000.f, x / a.getWidth());
            float db = g1 * (1.f - sig(2.f * std::log(f / f1))) + g2 * sig(2.f * std::log(f / f2));
            float y = a.getY() + (1.f - juce::jlimit(0.f, 1.f, (db + 20.f) / 40.f)) * a.getHeight();
            if (x == 0.f) line.startNewSubPath(a.getX() + x, y); else line.lineTo(a.getX() + x, y);
        }
        g.setColour(juce::Colour(0xff4aa8e0));
        g.strokePath(line, juce::PathStrokeType(1.4f));
    }
};

class TimeGraph : public juce::Component
{
public:
    explicit TimeGraph(RVerbProcessor& p) : proc(p) {}
    void paint(juce::Graphics& g) override
    {
        auto get = [this](const char* id) { return proc.apvts.getRawParameterValue(id)->load(); };
        auto a = getLocalBounds().toFloat().withTrimmedBottom(14.f);
        g.setColour(juce::Colour(0xff040a18));
        g.fillRect(a);

        const float pd = get("predelay"), size = get("size") / 100.f;
        const float T = get("time") * (get("expo") > 0.5f ? 0.75f : 1.f);
        const int type = juce::jlimit(0, 5, (int)get("type"));
        const float tmax = 200.f;
        auto X = [&](float ms) { return a.getX() + juce::jlimit(0.f, tmax, ms) / tmax * a.getWidth(); };
        auto Y = [&](float db) { return a.getY() + a.getHeight() * (0.10f + 0.9f * juce::jlimit(0.f, 1.f, -db / 60.f)); };

        juce::Path p;
        p.startNewSubPath(X(pd), a.getBottom());
        p.lineTo(X(pd + 20.f), Y(0.f));
        for (float t = pd + 25.f; t <= tmax; t += 5.f)
            p.lineTo(X(t), Y(-60.f * (t - pd - 20.f) * 0.001f / T));
        p.lineTo(X(tmax), Y(-60.f * (tmax - pd - 20.f) * 0.001f / T));
        p.lineTo(X(tmax), a.getBottom());
        p.closeSubPath();
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xffffa020), 0.f, a.getY(),
                                               juce::Colour(0xff8a4a00), 0.f, a.getBottom(), false));
        g.fillPath(p);

        g.setColour(juce::Colour(0xffffcf70));
        for (int k = 0; k < 12; ++k)
        {
            float u = (float)(k + 1) / 12.f;
            float t = pd + RVerbProcessor::kErMax[type] * size * std::pow(u, 1.4f);
            if (t > tmax) break;
            g.drawVerticalLine((int)X(t), a.getBottom() - a.getHeight() * 0.28f, a.getBottom());
        }
        g.setColour(juce::Colour(0xff6ea8ff));
        g.setFont(11.f);
        g.drawText("Time Response (ms)", a.toNearestInt().reduced(4, 2), juce::Justification::topLeft);

        g.setColour(juce::Colours::white);
        g.setFont(10.f);
        for (int ms = 20; ms <= 180; ms += 20)
            g.drawText(juce::String(ms), juce::Rectangle<float>(X((float)ms) - 14.f, a.getBottom() + 1.f, 28.f, 12.f).toNearestInt(),
                       juce::Justification::centred);
    }
private:
    RVerbProcessor& proc;
};

// ---------------------------------------------------------------- editor
class RVerbEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RVerbEditor(RVerbProcessor&);
    ~RVerbEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;

private:
    void timerCallback() override;

    RVerbProcessor& proc;
    RVLook laf;
    juce::Slider boxes[9], faders[8];
    juce::ComboBox typeBox;
    juce::TextButton decayBtn { "Linear" };
    DampGraph dampG;
    TimeGraph timeG;
    EqGraph eqG;
    float lvlL = -100.f, lvlR = -100.f, holdL = -100.f, holdR = -100.f;

    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sa;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> decayAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RVerbEditor)
};
