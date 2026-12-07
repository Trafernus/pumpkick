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

PumpKickEditor::PumpKickEditor (PumpKickProcessor& p)
    : AudioProcessorEditor (&p), proc (p), curve (p), wave (p)
{
    static const char* ids[]   = { "depth", "mix", "smooth", "offset", "hpf", "lpf", "thr", "out" };
    static const char* names[] = { "Depth", "Mix", "Smooth", "Offset", "SC HPF", "SC LPF", "Thresh", "Output" };

    mode.addItemList ({ "Internal", "MIDI", "Audio" }, 1);
    length.addItemList ({ "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars" }, 1);
    slot.addItemList ({ "Curve A", "Curve B", "Curve C", "Curve D" }, 1);
    shape.addItemList ({ "Classic", "Hard", "Soft", "Late" }, 1);
    shape.setTextWhenNothingSelected ("Shape");
    preset.setTextWhenNothingSelected ("Presets");

    modeA = std::make_unique<ComboAtt> (proc.apvts, "mode", mode);
    lenA = std::make_unique<ComboAtt> (proc.apvts, "length", length);
    slotA = std::make_unique<ComboAtt> (proc.apvts, "curveSel", slot);

    // Shape template -> active curve slot
    shape.onChange = [this]
    {
        const int i = shape.getSelectedItemIndex();
        if (i < 0) return;
        const int s = slot.getSelectedItemIndex();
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

    // User preset load
    preset.onChange = [this]
    {
        const int i = preset.getSelectedItemIndex();
        if (i < 0 || i >= presetFiles.size()) return;
        if (auto xml = juce::XmlDocument::parse (presetFiles[i]))
            if (xml->hasTagName (proc.apvts.state.getType()))
                proc.apvts.replaceState (juce::ValueTree::fromXml (*xml));
    };

    // User preset save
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

    for (auto* c : std::initializer_list<juce::Component*> { &mode, &length, &slot, &shape, &preset, &save, &curve, &wave })
        addAndMakeVisible (*c);

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
        k.l.setText (names[i], juce::dontSendNotification);
        k.l.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (k.s);
        addAndMakeVisible (k.l);
        k.a = std::make_unique<SliderAtt> (proc.apvts, ids[i], k.s);
    }

    refreshPresets ({});
    setSize (760, 540);
}

void PumpKickEditor::resized()
{
    auto r = getLocalBounds().reduced (12);

    auto top = r.removeFromTop (28);
    save.setBounds (top.removeFromRight (70).reduced (4, 0));
    const int w = top.getWidth() / 5;
    for (auto* c : { &mode, &length, &slot, &shape })
        c->setBounds (top.removeFromLeft (w).reduced (4, 0));
    preset.setBounds (top.reduced (4, 0));

    auto bottom = r.removeFromBottom (120);
    wave.setBounds (r.removeFromBottom (80).reduced (0, 4));
    curve.setBounds (r.reduced (0, 4));

    const int kw = bottom.getWidth() / (int) knobs.size();
    for (auto& k : knobs)
    {
        auto cell = bottom.removeFromLeft (kw);
        k.l.setBounds (cell.removeFromTop (16));
        k.s.setBounds (cell);
    }
}
