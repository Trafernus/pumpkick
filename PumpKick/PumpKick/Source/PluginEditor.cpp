#include "PluginEditor.h"

juce::File PumpKickEditor::presetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                 .getChildFile ("PumpKick").getChildFile ("Presets");
    d.createDirectory();
    return d;
}

void PumpKickEditor::refreshPresets (const juce::String& select)
{
    preset.clear (juce::dontSendNotification);
    presetFiles = presetDir().findChildFiles (juce::File::findFiles, false, "*.xml");
    int id = 1, selId = 0;
    for (auto& f : presetFiles)
    {
        preset.addItem (f.getFileNameWithoutExtension(), id);
        if (f.getFileNameWithoutExtension() == select) selId = id;
        ++id;
    }
    if (selId > 0) preset.setSelectedId (selId, juce::dontSendNotification);
}

void PumpKickEditor::savePreset (const juce::String& name)
{
    const auto n = juce::File::createLegalFileName (name.trim());
    if (n.isEmpty()) return;
    if (auto xml = proc.apvts.copyState().createXml())
        (void) xml->writeTo (presetDir().getChildFile (n + ".xml"));
    refreshPresets (n);
}

void PumpKickEditor::stepPreset (int d)
{
    const int n = presetFiles.size();
    if (n == 0) return;
    const int i = preset.getSelectedItemIndex();
    const int j = i < 0 ? (d > 0 ? 0 : n - 1) : (i + d + n) % n;
    preset.setSelectedItemIndex (j, juce::sendNotificationSync);
}

void PumpKickEditor::timerCallback()
{
    const int m = (int) proc.apvts.getRawParameterValue ("mode")->load();
    const bool en[8] = { true, true, true, m == 0, m == 2, m == 2, m == 2, true };
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        knobs[i].s.setEnabled (en[i]);
        knobs[i].l.setEnabled (en[i]);
    }
}

PumpKickEditor::PumpKickEditor (PumpKickProcessor& p)
    : AudioProcessorEditor (&p), proc (p), curve (p), shapes (p),
      triggerB (*p.apvts.getParameter ("mode"), { "SYNC", "MIDI", "AUDIO" }, 3),
      lengthB (*p.apvts.getParameter ("length"), { "1/16", "1/8", "1/4", "1/2", "1/1", "2/1" }, 6),
      slotB (*p.apvts.getParameter ("curveSel"), { "1", "2", "3", "4", "5", "6", "7", "8" }, 8)
{
    setLookAndFeel (&laf);

    static const char* ids[]   = { "mix", "depth", "smooth", "offset", "hpf", "lpf", "thr", "out" };
    static const char* names[] = { "MIX", "DEPTH", "SMOOTH", "OFFSET", "LOW CUT", "HIGH CUT", "THRESHOLD", "OUTPUT" };

    preset.setTextWhenNothingSelected ("Presets");
    preset.setJustificationType (juce::Justification::centred);
    preset.onChange = [this]
    {
        const int i = preset.getSelectedItemIndex();
        if (i < 0 || i >= presetFiles.size()) return;
        if (auto xml = juce::XmlDocument::parse (presetFiles[i]))
            if (xml->hasTagName (proc.apvts.state.getType()))
                proc.apvts.replaceState (juce::ValueTree::fromXml (*xml));
    };
    prev.onClick = [this] { stepPreset (-1); };
    next.onClick = [this] { stepPreset (1); };
    for (auto* b : { &prev, &next, &save })
        b->setColour (juce::TextButton::textColourOffId, djamp::textHi);
    save.onClick = [this]
    {
        juce::Component::SafePointer<PumpKickEditor> safe (this);
        auto* w = new juce::AlertWindow ("Save preset", "Name:", juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", "");
        w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
        {
            if (r == 1 && safe != nullptr) safe->savePreset (w->getTextEditorContents ("name"));
        }), true);
    };

    for (auto* c : std::initializer_list<juce::Component*> { &triggerB, &lengthB, &slotB, &preset, &save, &prev, &next,
                                                             &curve, &shapes })
        addAndMakeVisible (*c);

    const float pi = juce::MathConstants<float>::pi;
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        if ((int) i == kDepth)
        {
            k.s.setSliderStyle (juce::Slider::LinearHorizontal);
            k.s.setTextBoxStyle (juce::Slider::TextBoxRight, true, 64, 20);
        }
        else
        {
            k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k.s.setRotaryParameters (pi * 1.25f, pi * 2.75f, true);
            k.s.setTextBoxStyle (juce::Slider::TextBoxBelow, true, 100, (int) i == kMix ? 26 : 16);
        }
        k.s.setTextBoxIsEditable (false);
        k.l.setText (names[i], juce::dontSendNotification);
        k.l.setFont (djamp::font (11.0f, true, true));
        k.l.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (k.s);
        addAndMakeVisible (k.l);
        k.a = std::make_unique<SliderAtt> (proc.apvts, ids[i], k.s);
        if (auto* prm = proc.apvts.getParameter (ids[i]))
            k.s.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    }

    refreshPresets ({});
    setResizable (true, true);
    setResizeLimits (688, 432, 1376, 864);
    getConstrainer()->setFixedAspectRatio (860.0 / 540.0);
    setSize (860, 540);
    startTimerHz (8);
}

void PumpKickEditor::paint (juce::Graphics& g)
{
    const float sc = (float) getHeight() / 540.0f;
    g.fillAll (djamp::bg);
    g.setColour (djamp::panel);
    g.fillRoundedRectangle (leftR.toFloat(), 12.0f);

    auto lr = logoR;
    g.setColour (djamp::textLo);
    g.setFont (djamp::font (12.0f * sc, true, true));
    g.drawText ("DJAMP TOOLS  v1", lr.removeFromTop ((int) (18.0f * sc)), juce::Justification::centredLeft);
    g.setColour (djamp::accent);
    g.setFont (djamp::font (40.0f * sc, true, true));
    g.drawText ("PUMPKICK", lr, juce::Justification::centredLeft);
}

void PumpKickEditor::resized()
{
    const float sc = (float) getHeight() / 540.0f;
    auto S = [sc] (float v) { return juce::roundToInt (v * sc); };
    const int gap = S (8);

    auto r = getLocalBounds().reduced (S (14));
    leftR = r.removeFromLeft (S (246));
    r.removeFromLeft (S (14));

    // ---- left column ----
    auto left = leftR.reduced (S (12));
    logoR = left.removeFromTop (S (74));
    auto depthBlock = left.removeFromBottom (S (56));
    knobs[kDepth].l.setBounds (depthBlock.removeFromTop (S (16)));
    knobs[kDepth].s.setBounds (depthBlock);
    left.removeFromBottom (S (6));
    knobs[kMix].l.setBounds (left.removeFromTop (S (16)));
    knobs[kMix].s.setBounds (left);

    // ---- right column ----
    auto top = r.removeFromTop (S (34));
    lengthB.setBounds (top.removeFromLeft (S (276)));
    triggerB.setBounds (top.removeFromRight (S (204)));
    r.removeFromTop (gap);

    auto row2 = r.removeFromTop (S (30));
    slotB.setBounds (row2.removeFromLeft (S (288)));
    save.setBounds (row2.removeFromRight (S (58)).reduced (0, S (2)));
    row2.removeFromRight (S (4));
    next.setBounds (row2.removeFromRight (S (30)).reduced (0, S (2)));
    prev.setBounds (row2.removeFromRight (S (30)).reduced (0, S (2)));
    preset.setBounds (row2.reduced (S (4), S (2)));
    r.removeFromTop (gap);

    auto strip = r.removeFromBottom (S (86));
    r.removeFromBottom (gap);
    shapes.setBounds (r.removeFromBottom (S (88)));
    r.removeFromBottom (gap);
    curve.setBounds (r);

    const int kw = strip.getWidth() / 6;
    for (int i = 0; i < 6; ++i)
    {
        auto cell = strip.removeFromLeft (kw);
        auto& k = knobs[(size_t) (kSmooth + i)];
        k.l.setBounds (cell.removeFromTop (S (14)));
        k.s.setBounds (cell);
    }
}
