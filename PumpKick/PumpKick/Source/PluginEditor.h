#pragma once
#include "PluginProcessor.h"
#include "LookAndFeel.h"

//==============================================================================
class CurveComponent : public juce::Component, private juce::Timer
{
public:
    explicit CurveComponent (PumpKickProcessor& p) : proc (p) { startTimerHz (30); }

    void paint (juce::Graphics& g) override
    {
        g.setColour (djamp::panel);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
        g.setColour (djamp::border);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 8.0f, 1.0f);

        auto b = area();
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        for (int i = 0; i <= 8; ++i)
            g.drawVerticalLine ((int) (b.getX() + b.getWidth() * (float) i / 8.0f), b.getY(), b.getBottom());
        for (int j = 0; j <= 4; ++j)
            g.drawHorizontalLine ((int) (b.getY() + b.getHeight() * (float) j / 4.0f), b.getX(), b.getRight());

        float nd[PumpKickProcessor::numNodes];
        read (nd);
        juce::Path path;
        for (int x = 0; x <= 240; ++x)
        {
            const float p = (float) x / 240.0f;
            const float px = b.getX() + p * b.getWidth();
            const float py = b.getBottom() - PumpKickProcessor::evalCurve (nd, p) * b.getHeight();
            if (x == 0) path.startNewSubPath (px, py); else path.lineTo (px, py);
        }
        juce::Path fill (path);
        fill.lineTo (b.getRight(), b.getBottom());
        fill.lineTo (b.getX(), b.getBottom());
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (djamp::accent.withAlpha (0.38f), 0.0f, b.getY(),
                                                 djamp::accent2.withAlpha (0.02f), 0.0f, b.getBottom(), false));
        g.fillPath (fill);
        g.setColour (djamp::accent.withAlpha (0.18f));
        g.strokePath (path, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (djamp::accent);
        g.strokePath (path, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        for (int i = 0; i < PumpKickProcessor::numNodes; ++i)
        {
            const float px = b.getX() + b.getWidth() * (float) i / (float) (PumpKickProcessor::numNodes - 1);
            const float py = b.getBottom() - nd[i] * b.getHeight();
            const bool on = (i == hover || i == sel);
            const float r = on ? 7.5f : 5.5f;
            g.setColour (djamp::bg);
            g.fillEllipse (px - r, py - r, r * 2.0f, r * 2.0f);
            g.setColour (on ? juce::Colours::white : djamp::accent);
            g.drawEllipse (px - r, py - r, r * 2.0f, r * 2.0f, 2.0f);
        }

        const float hx = b.getX() + proc.uiPhase.load() * b.getWidth();
        g.setColour (djamp::hot.withAlpha (0.9f));
        g.fillRect (hx - 0.75f, b.getY(), 1.5f, b.getHeight());

        g.setColour (djamp::textLo);
        g.setFont (djamp::font (11.0f));
        g.drawText ("0 dB", (int) b.getX() + 4, (int) b.getY() + 2, 50, 14, juce::Justification::left);
        g.drawText ("-inf", (int) b.getX() + 4, (int) b.getBottom() - 16, 50, 14, juce::Justification::left);
        g.drawText ("CURVE " + juce::String::charToString ((juce::juce_wchar) ('A' + slot())),
                    (int) b.getRight() - 90, (int) b.getY() + 2, 86, 14, juce::Justification::right);
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int i = nodeAt (e.position.x);
        const float nx = area().getX() + area().getWidth() * (float) i / (float) (PumpKickProcessor::numNodes - 1);
        const int h = std::abs (e.position.x - nx) < 16.0f ? i : -1;
        if (h != hover) { hover = h; repaint(); }
    }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        sel = nodeAt (e.position.x);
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
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int i = nodeAt (e.position.x), s = slot();
        if (auto* p = proc.apvts.getParameter (PumpKickProcessor::nodeId (s, i)))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (PumpKickProcessor::presets()[(size_t) s][(size_t) i]);
            p->endChangeGesture();
        }
    }

private:
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (18.0f, 20.0f); }
    int slot() const { return (int) proc.apvts.getRawParameterValue ("curveSel")->load(); }
    int nodeAt (float x) const
    {
        auto b = area();
        const float t = juce::jlimit (0.0f, 1.0f, (x - b.getX()) / b.getWidth());
        return juce::roundToInt (t * (float) (PumpKickProcessor::numNodes - 1));
    }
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
    int sel = -1, selSlot = 0, hover = -1;
};

//==============================================================================
class WaveformComponent : public juce::Component, private juce::Timer
{
public:
    explicit WaveformComponent (PumpKickProcessor& p) : proc (p) { startTimerHz (30); }

    void paint (juce::Graphics& g) override
    {
        g.setColour (djamp::panel);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
        g.setColour (djamp::border);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 8.0f, 1.0f);

        auto b = getLocalBounds().toFloat().reduced (14.0f, 8.0f);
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
        draw (proc.waveIn, juce::Colours::grey.withAlpha (0.4f));
        draw (proc.waveOut, djamp::accent);

        g.setFont (djamp::font (10.0f, true));
        g.setColour (juce::Colours::grey);
        g.drawText ("IN", getWidth() - 74, 4, 30, 12, juce::Justification::right);
        g.setColour (djamp::accent);
        g.drawText ("OUT", getWidth() - 40, 4, 30, 12, juce::Justification::right);
    }

private:
    void timerCallback() override { repaint(); }
    PumpKickProcessor& proc;
};

//==============================================================================
// Group of radio-style buttons bound to a choice parameter
class ChoiceButtons : public juce::Component
{
public:
    ChoiceButtons (juce::RangedAudioParameter& p, const juce::StringArray& names, int columns)
        : cols (columns), att (p, [this] (float v) { setIndex ((int) std::lround (v)); }, nullptr)
    {
        for (int i = 0; i < names.size(); ++i)
        {
            auto* b = btns.add (new juce::TextButton (names[i]));
            b->setClickingTogglesState (false);
            b->onClick = [this, i] { att.setValueAsCompleteGesture ((float) i); };
            addAndMakeVisible (b);
        }
        att.sendInitialUpdate();
    }

    void resized() override
    {
        const int n = btns.size(), rows = (n + cols - 1) / cols;
        auto r = getLocalBounds();
        const int rh = r.getHeight() / rows;
        for (int row = 0; row < rows; ++row)
        {
            auto rr = r.removeFromTop (rh);
            const int bw = rr.getWidth() / cols;
            for (int c = 0; c < cols && row * cols + c < n; ++c)
                btns[row * cols + c]->setBounds (rr.removeFromLeft (bw).reduced (2));
        }
    }

private:
    void setIndex (int idx)
    {
        for (int i = 0; i < btns.size(); ++i)
            btns[i]->setToggleState (i == idx, juce::dontSendNotification);
    }

    int cols;
    juce::OwnedArray<juce::TextButton> btns;
    juce::ParameterAttachment att;
};

//==============================================================================
class PumpKickEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PumpKickEditor (PumpKickProcessor&);
    ~PumpKickEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    struct Knob
    {
        juce::Slider s;
        juce::Label l;
        std::unique_ptr<SliderAtt> a;
    };

    static juce::File presetDir();
    void refreshPresets (const juce::String& select);
    void savePreset (const juce::String& name);
    void stepPreset (int d);
    void timerCallback() override;

    PumpKickProcessor& proc;
    djamp::DjampLookAndFeel laf;
    CurveComponent curve;
    WaveformComponent wave;
    ChoiceButtons trigger, lengthB, curveSel;
    juce::ComboBox shape, preset;
    juce::TextButton save { "SAVE" }, prev { "<" }, next { ">" };
    juce::Array<juce::File> presetFiles;
    std::array<Knob, 8> knobs;

    juce::Rectangle<int> hdr, footR, panelR[4], capR[2];
};
