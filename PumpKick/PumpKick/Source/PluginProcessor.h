#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <vector>

class PumpKickProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numNodes = 16, numSlots = 8, numShapes = 16, waveSize = 512;
    static juce::String nodeId (int slot, int i) { return "c" + juce::String (slot) + "n" + juce::String (i); }
    static constexpr double lengthBeats[6] = { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0 };

    PumpKickProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PumpKick"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    struct CurvePreset { const char* name; float (*fn) (float); };
    static const std::array<CurvePreset, numShapes>& curvePresets();
    static float curveValue (int shape, int i);
    static int matchingShape (const float* nodes);
    void applyShape (int slot, int shape);
    void readNodes (int slot, float* out);

    // 0 = ducked, 1 = unity. p in [0,1]
    static float evalCurve (const float* n, float p)
    {
        p = juce::jlimit (0.0f, 1.0f, p) * (float) (numNodes - 1);
        const int i = juce::jmin ((int) p, numNodes - 2);
        float t = p - (float) i;
        t = t * t * (3.0f - 2.0f * t);
        return n[i] + (n[i + 1] - n[i]) * t;
    }

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> uiPhase { 1.0f };
    std::array<std::atomic<float>, waveSize> waveIn {}, waveOut {};
    std::atomic<int> wavePos { 0 };

private:
    double sr = 44100.0, freePhase = 0.0, trigPos = 0.0;
    bool active = false, gateOpen = false;
    int holdLeft = 0;
    float env = 0.0f, gain = 1.0f, lastHpf = -1.0f, lastLpf = -1.0f;
    std::vector<int> onsets;
    juce::dsp::IIR::Filter<float> hpf, lpf;

    std::atomic<float> *modeP = nullptr, *lenP = nullptr, *depthP = nullptr, *mixP = nullptr,
                       *smoothP = nullptr, *offsetP = nullptr, *hpfP = nullptr, *lpfP = nullptr,
                       *thrP = nullptr, *outP = nullptr;
    std::atomic<float>* curveSelP = nullptr;
    std::atomic<float>* nodeP[numSlots][numNodes] {};
    int waveCount = 0;
    float inPk = 0.0f, outPk = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PumpKickProcessor)
};
