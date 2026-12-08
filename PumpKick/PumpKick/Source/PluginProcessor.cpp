#include "PluginProcessor.h"
#include "PluginEditor.h"

using Coeffs = juce::dsp::IIR::Coefficients<float>;

namespace
{
float sm (float x) { x = juce::jlimit (0.0f, 1.0f, x); return x * x * (3.0f - 2.0f * x); }
float expo (float x) { return (1.0f - std::exp (-5.0f * x)) / (1.0f - std::exp (-5.0f)); }
}

const std::array<PumpKickProcessor::CurvePreset, PumpKickProcessor::numShapes>& PumpKickProcessor::curvePresets()
{
    static const std::array<CurvePreset, numShapes> p {{
        { "Classic",    [] (float x) { return expo (x); } },
        { "Pump",       [] (float x) { return sm (x); } },
        { "Late Pump",  [] (float x) { return sm ((x - 0.18f) / 0.82f); } },
        { "Hard Gate",  [] (float x) { return sm ((x - 0.10f) / 0.08f); } },
        { "Half Duck",  [] (float x) { return 0.45f + 0.55f * expo (x); } },
        { "Linear",     [] (float x) { return x; } },
        { "Slow In",    [] (float x) { return x * x; } },
        { "Fast Out",   [] (float x) { return std::sqrt (x); } },
        { "Half Gate",  [] (float x) { return sm ((x - 0.50f) / 0.07f); } },
        { "Bell",       [] (float x) { return std::sin (3.14159265f * x); } },
        { "Reverse",    [] (float x) { return 1.0f - x; } },
        { "Double",     [] (float x) { return x < 0.5f ? sm (x * 2.0f) : sm ((x - 0.5f) * 2.0f); } },
        { "Triple",     [] (float x) { const float t = x * 3.0f; const int k = juce::jmin (2, (int) t); return sm (t - (float) k); } },
        { "Stutter",    [] (float x) { const int k = juce::jmin (3, (int) (x * 4.0f)); return (k % 2 == 0) ? 0.15f : 1.0f; } },
        { "Soft Duck",  [] (float x) { return 0.65f + 0.35f * sm (x); } },
        { "Quick Rise", [] (float x) { return juce::jmin (1.0f, x * 2.2f); } }
    }};
    return p;
}

float PumpKickProcessor::curveValue (int shape, int i)
{
    const auto& cp = curvePresets()[(size_t) juce::jlimit (0, numShapes - 1, shape)];
    return juce::jlimit (0.0f, 1.0f, cp.fn ((float) i / (float) (numNodes - 1)));
}

int PumpKickProcessor::matchingShape (const float* nodes)
{
    for (int s = 0; s < numShapes; ++s)
    {
        float worst = 0.0f;
        for (int i = 0; i < numNodes; ++i) worst = juce::jmax (worst, std::abs (nodes[i] - curveValue (s, i)));
        if (worst < 0.02f) return s;
    }
    return -1;
}

void PumpKickProcessor::readNodes (int slot, float* out)
{
    for (int i = 0; i < numNodes; ++i)
        out[i] = apvts.getParameter (nodeId (slot, i))->getValue();
}

void PumpKickProcessor::applyShape (int slot, int shape)
{
    for (int i = 0; i < numNodes; ++i)
        if (auto* p = apvts.getParameter (nodeId (slot, i)))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (curveValue (shape, i));
            p->endChangeGesture();
        }
}

juce::AudioProcessorValueTreeState::ParameterLayout PumpKickProcessor::createLayout()
{
    using namespace juce;
    using NR = NormalisableRange<float>;
    std::vector<std::unique_ptr<RangedAudioParameter>> ps;

    auto pct = [] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; };
    auto ms  = [] (float v, int) { return String (v, 1) + " ms"; };
    auto hz  = [] (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (roundToInt (v)) + " Hz"; };
    auto db  = [] (float v, int) { return String (v, 1) + " dB"; };
    auto attr = [] (std::function<String (float, int)> fn) { return AudioParameterFloatAttributes().withStringFromValueFunction (fn); };

    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Trigger",
                  StringArray { "Internal", "MIDI", "Audio" }, 0));
    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "length", 1 }, "Length",
                  StringArray { "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars" }, 2));
    ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "depth", 1 }, "Depth", NR (0.f, 1.f, 0.001f), 1.f, attr (pct)));
    ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix", NR (0.f, 1.f, 0.001f), 1.f, attr (pct)));
    ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "smooth", 1 }, "Smooth", NR (0.f, 50.f, 0.1f), 3.f, attr (ms)));
    ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "offset", 1 }, "Offset", NR (-0.5f, 0.5f, 0.001f), 0.f, attr (pct)));
    ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "hpf", 1 }, "SC HPF", NR (20.f, 2000.f, 1.f, 0.4f), 20.f, attr (hz)));
    ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "lpf", 1 }, "SC LPF", NR (200.f, 20000.f, 1.f, 0.4f), 20000.f, attr (hz)));
    ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "thr", 1 }, "Threshold", NR (-60.f, 0.f, 0.1f), -24.f, attr (db)));
    ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "out", 1 }, "Output", NR (-24.f, 12.f, 0.1f), 0.f, attr (db)));

    StringArray slotNames;
    for (int s = 0; s < numSlots; ++s) slotNames.add (String (s + 1));
    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "curveSel", 1 }, "Curve", slotNames, 0));
    for (int s = 0; s < numSlots; ++s)
        for (int i = 0; i < numNodes; ++i)
            ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { nodeId (s, i), 1 },
                          "Curve " + String (s + 1) + " pt " + String (i + 1), NR (0.f, 1.f, 0.001f), curveValue (s, i),
                          AudioParameterFloatAttributes().withAutomatable (false)));

    return { ps.begin(), ps.end() };
}

PumpKickProcessor::PumpKickProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    modeP = apvts.getRawParameterValue ("mode");
    lenP = apvts.getRawParameterValue ("length");
    depthP = apvts.getRawParameterValue ("depth");
    mixP = apvts.getRawParameterValue ("mix");
    smoothP = apvts.getRawParameterValue ("smooth");
    offsetP = apvts.getRawParameterValue ("offset");
    hpfP = apvts.getRawParameterValue ("hpf");
    lpfP = apvts.getRawParameterValue ("lpf");
    thrP = apvts.getRawParameterValue ("thr");
    outP = apvts.getRawParameterValue ("out");
    curveSelP = apvts.getRawParameterValue ("curveSel");
    for (int s = 0; s < numSlots; ++s)
        for (int i = 0; i < numNodes; ++i)
            nodeP[s][i] = apvts.getRawParameterValue (nodeId (s, i));
}

bool PumpKickProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto st = juce::AudioChannelSet::stereo(), mo = juce::AudioChannelSet::mono();
    const auto out = l.getMainOutputChannelSet();
    if (out != l.getMainInputChannelSet() || (out != st && out != mo)) return false;
    const auto sc = l.getChannelSet (true, 1);
    return sc.isDisabled() || sc == st || sc == mo;
}

void PumpKickProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    hpf.coefficients = Coeffs::makeHighPass (sr, 20.0f);
    lpf.coefficients = Coeffs::makeLowPass (sr, 20000.0f);
    hpf.reset(); lpf.reset();
    lastHpf = lastLpf = -1.0f;
    env = 0.0f; gain = 1.0f; active = false; gateOpen = false; holdLeft = 0; trigPos = 0.0;
    onsets.clear();
    onsets.reserve (512);
    waveCount = 0; inPk = outPk = 0.0f;
    for (auto& a : waveIn) a.store (0.0f);
    for (auto& a : waveOut) a.store (0.0f);
}

void PumpKickProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buf.getNumSamples();
    auto main = getBusBuffer (buf, true, 0);
    auto sc = getBusBuffer (buf, true, 1);
    const int nch = main.getNumChannels(), nsc = sc.getNumChannels();

    // Host transport
    double bpm = 120.0, ppq = 0.0;
    bool sync = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = juce::jmax (20.0, *b);
            if (pos->getIsPlaying())
                if (auto q = pos->getPpqPosition()) { ppq = *q; sync = true; }
        }

    const int mode = (int) modeP->load();
    const double beats = lengthBeats[juce::jlimit (0, 5, (int) lenP->load())];
    const double lenSamples = juce::jmax (1.0, beats * 60.0 / bpm * sr);
    const double inc = 1.0 / lenSamples;
    double phase = sync ? std::fmod (ppq / beats, 1.0) : freePhase;

    // Params snapshot
    const float depth = depthP->load(), mix = mixP->load(), off = offsetP->load();
    const float outG = juce::Decibels::decibelsToGain (outP->load());
    const float thr = juce::Decibels::decibelsToGain (thrP->load());
    const float smoothMs = smoothP->load();
    const float sCoef = smoothMs > 0.01f ? std::exp (-1.0f / (smoothMs * 0.001f * (float) sr)) : 0.0f;
    const float envDecay = std::exp (-1.0f / (0.01f * (float) sr));
    const int slot = juce::jlimit (0, numSlots - 1, (int) curveSelP->load());
    float nodes[numNodes];
    for (int i = 0; i < numNodes; ++i) nodes[i] = nodeP[slot][i]->load();
    const int waveEvery = juce::jmax (1, (int) (sr / 200.0));

    const float h = hpfP->load(), l = juce::jmin (lpfP->load(), (float) (0.45 * sr));
    if (h != lastHpf) { *hpf.coefficients = *Coeffs::makeHighPass (sr, h); lastHpf = h; }
    if (l != lastLpf) { *lpf.coefficients = *Coeffs::makeLowPass (sr, l); lastLpf = l; }

    // MIDI note-on onsets (sample accurate)
    onsets.clear();
    if (mode == 1)
        for (const auto meta : midi)
            if (meta.getMessage().isNoteOn() && onsets.size() < onsets.capacity())
                onsets.push_back (meta.samplePosition);
    size_t oi = 0;

    double p = 1.0;
    for (int i = 0; i < n; ++i)
    {
        if (mode == 0)
        {
            p = phase + (double) off;
            p -= std::floor (p);
            phase += inc;
            if (phase >= 1.0) phase -= 1.0;
        }
        else
        {
            if (mode == 1)
            {
                while (oi < onsets.size() && onsets[oi] <= i) { trigPos = 0.0; active = true; ++oi; }
            }
            else
            {
                float x = 0.0f;
                for (int c = 0; c < nsc; ++c) x += sc.getSample (c, i);
                if (nsc > 0) x /= (float) nsc;
                x = lpf.processSample (hpf.processSample (x));
                env = juce::jmax (std::abs (x), env * envDecay);
                if (holdLeft > 0) --holdLeft;
                if (! gateOpen && env > thr && holdLeft <= 0)
                {
                    gateOpen = true; trigPos = 0.0; active = true;
                    holdLeft = (int) (0.03 * sr);
                }
                else if (gateOpen && env < thr * 0.5f) gateOpen = false;
            }

            if (active)
            {
                p = trigPos / lenSamples;
                trigPos += 1.0;
                if (p >= 1.0) { active = false; p = 1.0; }
            }
            else p = 1.0;
        }

        const float c = evalCurve (nodes, (float) p);
        const float target = 1.0f - depth * (1.0f - c);
        gain = target + sCoef * (gain - target);
        const float g = (1.0f - mix + mix * gain) * outG;
        const float a = nch > 0 ? std::abs (main.getReadPointer (0)[i]) : 0.0f;
        for (int ch = 0; ch < nch; ++ch) main.getWritePointer (ch)[i] *= g;
        inPk = juce::jmax (inPk, a);
        outPk = juce::jmax (outPk, a * g);
        if (++waveCount >= waveEvery)
        {
            const int w = wavePos.load();
            waveIn[(size_t) w].store (inPk);
            waveOut[(size_t) w].store (outPk);
            wavePos.store ((w + 1) % waveSize);
            waveCount = 0; inPk = outPk = 0.0f;
        }
    }

    if (mode == 0 && ! sync) freePhase = phase;
    uiPhase.store ((float) p);
}

juce::AudioProcessorEditor* PumpKickProcessor::createEditor() { return new PumpKickEditor (*this); }

void PumpKickProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void PumpKickProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PumpKickProcessor(); }
