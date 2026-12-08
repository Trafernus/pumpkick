#pragma once
#include "PluginProcessor.h"
#include "LookAndFeel.h"

//==============================================================================
// Main display: waveform (in/out) + editable sidechain curve
class CurveComponent : public juce::Component, private juce::Timer
{
public:
    explicit CurveComponent (PumpKickProcessor& p) : proc (p) { startTimerHz (30); }

    void paint (juce::Graphics& g) override
    {
        auto full = getLocalBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff141414), 0.0f, 0.0f,
                                                 juce::Colour (0xff090909), 0.0f, full.getBottom(), false));
        g.fillRoundedRectangle (full, 10.0f);

        auto b = area();
        for (int i = 0; i <= 16; ++i)
        {
            g.setColour (juce::Colours::white.withAlpha (i % 4 == 0 ? 0.08f : 0.03f));
            g.drawVerticalLine ((int) (b.getX() + b.getWidth() * (float) i / 16.0f), b.getY(), b.getBottom());
        }
        g.setColour (juce::Colours::white.withAlpha (0.03f));
        for (int j = 1; j < 4; ++j)
            g.drawHorizontalLine ((int) (b.getY() + b.getHeight() * (float) j / 4.0f), b.getX(), b.getRight());

        // waveform
        constexpr int N = PumpKickProcessor::waveSize;
        const int w0 = proc.wavePos.load();
        const float mid = b.getCentreY(), half = b.getHeight() * 0.46f, bw = b.getWidth() / (float) N + 0.5f;
        auto drawWave = [&] (const auto& arr, juce::Colour c)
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
        drawWave (proc.waveIn, juce::Colour (0xff8c8c8c).withAlpha (0.38f));
        drawWave (proc.waveOut, djamp::accent.withAlpha (0.35f));

        // curve
        float nd[PumpKickProcessor::numNodes];
        read (nd);
        juce::Path path;
        for (int x = 0; x <= 300; ++x)
        {
            const float p = (float) x / 300.0f;
            const float px = b.getX() + p * b.getWidth();
            const float py = b.getBottom() - PumpKickProcessor::evalCurve (nd, p) * b.getHeight();
            if (x == 0) path.startNewSubPath (px, py); else path.lineTo (px, py);
        }
        juce::Path fill (path);
        fill.lineTo (b.getRight(), b.getBottom());
        fill.lineTo (b.getX(), b.getBottom());
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (djamp::accent.withAlpha (0.20f), 0.0f, b.getY(),
                                                 djamp::accent.withAlpha (0.0f), 0.0f, b.getBottom(), false));
        g.fillPath (fill);
        g.setColour (djamp::accent);
        g.strokePath (path, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        for (int i = 0; i < PumpKickProcessor::numNodes; ++i)
        {
            const float px = b.getX() + b.getWidth() * (float) i / (float) (PumpKickProcessor::numNodes - 1);
            const float py = b.getBottom() - nd[i] * b.getHeight();
            const bool on = (i == hover || i == sel);
            const float r = on ? 6.5f : 4.0f;
            g.setColour (on ? juce::Colours::white : djamp::bg);
            g.fillEllipse (px - r, py - r, r * 2.0f, r * 2.0f);
            g.setColour (djamp::accent);
            g.drawEllipse (px - r, py - r, r * 2.0f, r * 2.0f, 1.8f);
        }

        // playhead
        const float hx = b.getX() + proc.uiPhase.load() * b.getWidth();
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.fillRect (hx - 0.75f, b.getY(), 1.5f, b.getHeight());
        g.setColour (juce::Colour (0xff3a3a3a));
        g.fillRoundedRectangle (hx - 8.0f, b.getY() - 2.0f, 16.0f, 16.0f, 3.0f);

        // title
        const int sh = PumpKickProcessor::matchingShape (nd);
        g.setColour (djamp::textLo);
        g.setFont (djamp::font (11.0f, true, true));
        g.drawText ("CURVE " + juce::String (slot() + 1) + "  -  "
                        + (sh >= 0 ? juce::String (PumpKickProcessor::curvePresets()[(size_t) sh].name).toUpperCase() : juce::String ("CUSTOM")),
                    (int) b.getX() + 6, (int) b.getBottom() - 18, 220, 14, juce::Justification::left);

        g.setColour (djamp::border);
        g.drawRoundedRectangle (full.reduced (0.5f), 10.0f, 1.0f);
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int i = nodeAt (e.position.x);
        const auto b = area();
        const float nx = b.getX() + b.getWidth() * (float) i / (float) (PumpKickProcessor::numNodes - 1);
        const int h = std::abs (e.position.x - nx) < 12.0f ? i : -1;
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
            p->setValueNotifyingHost (PumpKickProcessor::curveValue (s, i));
            p->endChangeGesture();
        }
    }

private:
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (14.0f, 18.0f); }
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
// 2 x 8 grid of sidechain wave presets with drawn icons
class ShapeGrid : public juce::Component, private juce::Timer
{
public:
    explicit ShapeGrid (PumpKickProcessor& p) : proc (p) { startTimerHz (10); }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        const float cw = b.getWidth() / 8.0f, ch = b.getHeight() / 2.0f;
        for (int idx = 0; idx < PumpKickProcessor::numShapes; ++idx)
        {
            auto r = juce::Rectangle<float> ((float) (idx % 8) * cw, (float) (idx / 8) * ch, cw, ch).reduced (3.0f);
            const bool on = idx == current, hov = idx == hover;
            g.setColour (on ? djamp::accent : (hov ? juce::Colour (0xff353535) : djamp::btn));
            g.fillRoundedRectangle (r, 7.0f);

            auto ic = r.reduced (r.getWidth() * 0.2f, r.getHeight() * 0.24f);
            juce::Path p;
            for (int k = 0; k <= 24; ++k)
            {
                const float x = (float) k / 24.0f;
                const float y = juce::jlimit (0.0f, 1.0f, PumpKickProcessor::curvePresets()[(size_t) idx].fn (x));
                const float px = ic.getX() + x * ic.getWidth(), py = ic.getBottom() - y * ic.getHeight();
                if (k == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
            }
            g.setColour (on ? juce::Colour (0xff121212) : (hov ? djamp::textHi : djamp::textLo));
            g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { setHover (indexAt (e.position)); }
    void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = indexAt (e.position);
        if (i >= 0) proc.applyShape ((int) proc.apvts.getRawParameterValue ("curveSel")->load(), i);
    }

private:
    int indexAt (juce::Point<float> p) const
    {
        const int c = (int) (p.x / ((float) getWidth() / 8.0f)), r = (int) (p.y / ((float) getHeight() / 2.0f));
        return (c >= 0 && c < 8 && r >= 0 && r < 2) ? r * 8 + c : -1;
    }
    void setHover (int h) { if (h != hover) { hover = h; repaint(); } }
    void timerCallback() override
    {
        float nd[PumpKickProcessor::numNodes];
        proc.readNodes ((int) proc.apvts.getRawParameterValue ("curveSel")->load(), nd);
        const int m = PumpKickProcessor::matchingShape (nd);
        if (m != current) { current = m; repaint(); }
    }

    PumpKickProcessor& proc;
    int current = -1, hover = -1;
};

//==============================================================================
// Pill-style radio buttons bound to a choice parameter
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
            b->getProperties().set ("pill", true);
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
                btns[row * cols + c]->setBounds (rr.removeFromLeft (bw).reduced (1));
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
    enum { kMix, kDepth, kSmooth, kOffset, kHpf, kLpf, kThr, kOut };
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
    ShapeGrid shapes;
    ChoiceButtons triggerB, lengthB, slotB;
    juce::ComboBox preset;
    juce::TextButton save { "SAVE" }, prev { "<" }, next { ">" };
    juce::Array<juce::File> presetFiles;
    std::array<Knob, 8> knobs;

    juce::Rectangle<int> leftR, logoR;
};
