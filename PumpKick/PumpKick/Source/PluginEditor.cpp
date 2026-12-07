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
    : AudioProcessorEditor (&p), proc (p), curve (p), wave (p),
      trigger (*p.apvts.getParameter ("mode"), { "INTERNAL", "MIDI", "AUDIO" }, 3),
      lengthB (*p.apvts.getParameter ("length"), { "1/16", "1/8", "1/4", "1/2", "1 BAR", "2 BARS" }, 3),
      curveSel (*p.apvts.getParameter ("curveSel"), { "A", "B", "C", "D" }, 4)
{
    setLookAndFeel (&laf);

    static const char* ids[]   = { "depth", "mix", "smooth", "offset", "hpf", "lpf", "thr", "out" };
    static const char* names[] = { "DEPTH", "MIX", "SMOOTH", "OFFSET", "LOW CUT", "HIGH CUT", "THRESHOLD", "OUTPUT" };

    shape.addItemList ({ "Classic", "Hard", "Soft", "Late" }, 1);
    shape.setTextWhenNothingSelected ("Shape");
    shape.onChange = [this]
    {
        const int i = shape.getSelectedItemIndex();
        if (i < 0) return;
        const int s = (int) proc.apvts.getRawParameterValue ("curveSel")->load();
        const auto& pr = PumpKickProcessor::presets()[(size_t) i];
        for (int k = 0; k < PumpKickProcessor::numNodes; ++k)
            if (auto* prm = proc.apvts.getParameter (PumpKickProcessor::nodeId (s, k)))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (pr[(size_t) k]);
                prm->endChangeGesture();
            }
        shape.setSelectedId (0, juce::dontSendNotification);
    };

    preset.setTextWhenNothingSelected ("Presets");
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

    for (auto* c : std::initializer_list<juce::Component*> { &trigger, &lengthB, &curveSel, &shape, &preset,
                                                             &save, &prev, &next, &curve, &wave })
        addAndMakeVisible (*c);

    const float pi = juce::MathConstants<float>::pi;
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.s.setRotaryParameters (pi * 1.25f, pi * 2.75f, true);
        k.s.setTextBoxStyle (juce::Slider::TextBoxBelow, true, 90, 18);
        k.s.setTextBoxIsEditable (false);
        k.l.setText (names[i], juce::dontSendNotification);
        k.l.setFont (djamp::font (11.0f, true));
        k.l.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (k.s);
        addAndMakeVisible (k.l);
        k.a = std::make_unique<SliderAtt> (proc.apvts, ids[i], k.s);
        if (auto* prm = proc.apvts.getParameter (ids[i]))
            k.s.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    }

    refreshPresets ({});
    setResizable (true, true);
    setResizeLimits (720, 448, 1440, 896);
    getConstrainer()->setFixedAspectRatio (900.0 / 560.0);
    setSize (900, 560);
    startTimerHz (8);
}

void PumpKickEditor::paint (juce::Graphics& g)
{
    const float sc = (float) getHeight() / 560.0f;
    g.fillAll (djamp::bg);

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff181d26), 0.0f, 0.0f,
                                             juce::Colour (0xff0f1217), 0.0f, (float) hdr.getBottom(), false));
    g.fillRect (hdr);
    g.setColour (djamp::accent.withAlpha (0.55f));
    g.fillRect (hdr.getX(), hdr.getBottom() - 1, hdr.getWidth(), 1);

    juce::AttributedString as;
    as.setJustification (juce::Justification::centredLeft);
    as.append ("DJAMP ", djamp::font (22.0f * sc, true), djamp::textHi);
    as.append ("TOOLS", djamp::font (22.0f * sc, true), djamp::accent);
    as.draw (g, hdr.toFloat().withTrimmedLeft (18.0f * sc));

    g.setColour (djamp::textHi);
    g.setFont (djamp::font (15.0f * sc, true));
    g.drawText ("PUMPKICK", hdr, juce::Justification::centred);

    const char* titles[4] = { "TRIGGER", "SHAPE", "SIDECHAIN", "OUTPUT" };
    for (int i = 0; i < 4; ++i)
    {
        auto r = panelR[i].toFloat();
        g.setColour (djamp::panel);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (djamp::border);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
        g.setColour (djamp::accent);
        g.fillRoundedRectangle (r.getX() + 12.0f * sc, r.getY() + 11.0f * sc, 3.0f * sc, 11.0f * sc, 1.5f);
        g.setColour (djamp::textLo);
        g.setFont (djamp::font (11.0f * sc, true));
        g.drawText (titles[i], (int) (r.getX() + 22.0f * sc), (int) r.getY() + (int) (8.0f * sc),
                    (int) (150.0f * sc), (int) (18.0f * sc), juce::Justification::left);
    }

    g.setFont (djamp::font (10.0f * sc, true));
    g.setColour (djamp::textLo);
    g.drawText ("SOURCE", capR[0], juce::Justification::left);
    g.drawText ("LENGTH", capR[1], juce::Justification::left);

    g.setFont (djamp::font (10.5f * sc));
    g.drawText ("DJAMP Tools v1", footR.reduced (16), juce::Justification::centredLeft);
    g.drawText ("Double-click a node or knob to reset", footR.reduced (16), juce::Justification::centredRight);
}

void PumpKickEditor::resized()
{
    const float sc = (float) getHeight() / 560.0f;
    auto S = [sc] (float v) { return juce::roundToInt (v * sc); };
    const int gap = S (10);

    auto r = getLocalBounds();
    hdr = r.removeFromTop (S (56));
    footR = r.removeFromBottom (S (24));
    r.reduce (S (14), S (8));

    auto hc = hdr.reduced (S (14), S (13));
    save.setBounds (hc.removeFromRight (S (74)));
    hc.removeFromRight (S (4));
    next.setBounds (hc.removeFromRight (S (32)));
    preset.setBounds (hc.removeFromRight (S (200)));
    prev.setBounds (hc.removeFromRight (S (32)));

    auto ctrl = r.removeFromBottom (S (176));
    r.removeFromBottom (gap);
    wave.setBounds (r.removeFromBottom (S (62)));
    r.removeFromBottom (gap);

    auto toolbar = r.removeFromTop (S (36));
    curveSel.setBounds (toolbar.removeFromLeft (S (190)));
    toolbar.removeFromLeft (gap);
    shape.setBounds (toolbar.removeFromLeft (S (130)).reduced (0, S (4)));
    r.removeFromTop (S (4));
    curve.setBounds (r);

    const float unit = (float) (ctrl.getWidth() - 3 * gap) / 11.0f;
    const int widths[4] = { 3, 4, 3, 1 };
    for (int i = 0; i < 4; ++i)
    {
        panelR[i] = ctrl.removeFromLeft (juce::roundToInt (unit * (float) widths[i]));
        ctrl.removeFromLeft (gap);
    }

    auto c0 = panelR[0].reduced (S (10), S (6));
    c0.removeFromTop (S (22));
    capR[0] = c0.removeFromTop (S (14));
    trigger.setBounds (c0.removeFromTop (S (34)));
    c0.removeFromTop (S (4));
    capR[1] = c0.removeFromTop (S (14));
    lengthB.setBounds (c0.removeFromTop (juce::jmin (c0.getHeight(), S (62))));

    auto placeKnobs = [&] (juce::Rectangle<int> p, int first, int count)
    {
        auto c = p.reduced (S (6), S (4));
        c.removeFromTop (S (22));
        const int w = c.getWidth() / count;
        for (int i = 0; i < count; ++i)
        {
            auto cell = c.removeFromLeft (w);
            knobs[(size_t) (first + i)].l.setBounds (cell.removeFromTop (S (16)));
            knobs[(size_t) (first + i)].s.setBounds (cell);
        }
    };
    placeKnobs (panelR[1], 0, 4);
    placeKnobs (panelR[2], 4, 3);
    placeKnobs (panelR[3], 7, 1);
}
