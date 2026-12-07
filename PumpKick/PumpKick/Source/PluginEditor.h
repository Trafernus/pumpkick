#pragma once
#include "PluginProcessor.h"

class CurveComponent : public juce::Component, private juce::Timer
{
public:
    explicit CurveComponent (PumpKickProcessor& p) : proc (p) { startTimerHz (30); }

    void paint (juce::Graphics& g) override
    {
        g.setColour (juce::Colour (0xff14161b));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
        auto b = area();
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        for (int i = 0; i <= 8; ++i)
            g.drawVerticalLine ((int) (b.getX() + b.getWidth() * (float) i / 8.0f), b.getY(), b.getBottom());

        float nd[PumpKickProcessor::numNodes];
        read (nd);
        juce::Path path;
        for (int x = 0; x <= 200; ++x)
        {
            const float p = (float) x / 200.0f;
            const float px = b.getX() + p * b.getWidth();
            const float py = b.getBottom() - PumpKickProcessor::evalCurve (nd, p) * b.getHeight();
            if (x == 0) path.startNewSubPath (px, py); else path.lineTo (px, py);
        }
        juce::Path fill (path);
        fill.lineTo (b.getRight(), b.getBottom());
        fill.lineTo (b.getX(), b.getBottom());
        fill.closeSubPath();
        g.setColour (juce::Colour (0xff22d3ee).withAlpha (0.15f));
        g.fillPath (fill);
        g.setColour (juce::Colour (0xff22d3ee));
        g.strokePath (path, juce::PathStrokeType (2.0f));
        for (int i = 0; i < PumpKickProcessor::numNodes; ++i)
        {
            const float px = b.getX() + b.getWidth() * (float) i / (float) (PumpKickProcessor::numNodes - 1);
            const float py = b.getBottom() - nd[i] * b.getHeight();
            g.setColour (juce::Colours::white);
            g.fillEllipse (px - 5.0f, py - 5.0f, 10.0f, 10.0f);
        }
        g.setColour (juce::Colours::orange.withAlpha (0.8f));
        g.drawVerticalLine ((int) (b.getX() + proc.uiPhase.load() * b.getWidth()), b.getY(), b.getBottom());
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        auto b = area();
        const float t = juce::jlimit (0.0f, 1.0f, (e.position.x - b.getX()) / b.getWidth());
        sel = juce::roundToInt (t * (float) (PumpKickProcessor::numNodes - 1));
        selSlot = slot();
        if (auto* p = param()) p->beginChangeGesture();
        mouseDrag (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        auto b = area();
        if (auto* p = param())
            p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (b.getBottom() - e.position.y) / b.getHeight()));
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (auto* p = param()) p->endChangeGesture();
        sel = -1;
    }

private:
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (14.0f); }
    int slot() const { return (int) proc.apvts.getRawParameterValue ("curveSel")->load(); }
    juce::RangedAudioParameter* param() const
    {
        return sel >= 0 ? proc.apvts.getParameter (PumpKickProcessor::nodeId (selSlot, sel)) : nullptr;
    }
    void read (float* nd) const
    {
        const int s = slot();
        for (int i = 0; i < PumpKickProcessor::numNodes; ++i)
            nd[i] = proc.apvts.getParameter (PumpKickProcessor::nodeId (s, i))->getValue();
    }
    void timerCallback() override { repaint(); }

    PumpKickProcessor& proc;
    int sel = -1, selSlot = 0;
};

class WaveformComponent : public juce::Component, private juce::Timer
{
public:
    explicit WaveformComponent (PumpKickProcessor& p) : proc (p) { startTimerHz (30); }

    void paint (juce::Graphics& g) override
    {
        g.setColour (juce::Colour (0xff14161b));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
        auto b = getLocalBounds().toFloat().reduced (8.0f, 6.0f);
        constexpr int N = PumpKickProcessor::waveSize;
        const int w0 = proc.wavePos.load();
        const float mid = b.getCentreY(), half = b.getHeight() * 0.5f, bw = b.getWidth() / (float) N + 0.5f;

        auto draw = [&] (const auto& arr, juce::Colour c)
        {
            juce::Path pth;
            for (int k = 0; k < N; ++k)
            {
                const float v = juce::jlimit (0.0f, 1.0f, arr[(size_t) ((w0 + k) % N)].load());
                pth.addRectangle (b.getX() + b.getWidth() * (float) k / (float) N, mid - v * half, bw, 2.0f * v * half);
            }
            g.setColour (c);
            g.fillPath (pth);
        };
        draw (proc.waveIn, juce::Colours::grey.withAlpha (0.45f));
        draw (proc.waveOut, juce::Colour (0xff22d3ee));
    }

private:
    void timerCallback() override { repaint(); }
    PumpKickProcessor& proc;
};

class PumpKickEditor : public juce::AudioProcessorEditor
{
public:
    explicit PumpKickEditor (PumpKickProcessor&);
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff0d0e12)); }
    void resized() override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    struct Knob
    {
        juce::Slider s;
        juce::Label l;
        std::unique_ptr<SliderAtt> a;
    };

    static juce::File presetDir();
    void refreshPresets (const juce::String& select);
    void savePreset (const juce::String& name);

    PumpKickProcessor& proc;
    CurveComponent curve;
    WaveformComponent wave;
    juce::ComboBox mode, length, slot, shape, preset;
    juce::TextButton save { "Save" };
    juce::Array<juce::File> presetFiles;
    std::unique_ptr<ComboAtt> modeA, lenA, slotA;
    std::array<Knob, 8> knobs;
};
