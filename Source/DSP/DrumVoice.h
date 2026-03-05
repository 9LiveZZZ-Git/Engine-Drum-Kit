#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "SynthEngine.h"
#include "AHDSR.h"
#include "PadParams.h"

class DrumVoice : public juce::SynthesiserVoice
{
public:
    DrumVoice();

    bool canPlaySound (juce::SynthesiserSound*) override;
    void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int pitchWheel) override;
    void stopNote (float velocity, bool allowTailOff) override;
    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}
    void renderNextBlock (juce::AudioBuffer<float>&, int startSample, int numSamples) override;

    void setEngine (std::unique_ptr<SynthEngine> newEngine);
    SynthEngine* getEngine() const { return activeEngine; }

    // Pre-allocate all engine types for RT-safe switching
    void initEnginePool();
    void selectEngine (EngineType type);
    void prepareEngines (double sampleRate, int samplesPerBlock);

    int getPadIndex() const { return padIndex; }
    void setPadIndex (int idx) { padIndex = idx; }
    int getChokeGroup() const { return chokeGroup; }
    void setChokeGroup (int group) { chokeGroup = group; }

    void setParams (const PadParams* p) { params = p; }
    void quickFadeOut (int fadeSamples);

    // Voice age for oldest-first stealing
    void setVoiceAge (uint64_t age) { voiceAge = age; }
    uint64_t getVoiceAge() const { return voiceAge; }

    // PadBus pointer for routing
    void setPadBus (class PadBus* bus) { padBus = bus; }

private:
    void updateParametersFromAPVTS();
    void updateFilterType (int type);

    // Engine pool — one of each type, pre-allocated
    static constexpr int kNumEngineTypes = 4;
    std::unique_ptr<SynthEngine> enginePool[kNumEngineTypes];
    SynthEngine* activeEngine = nullptr;

    // Legacy single-engine for setEngine() compatibility
    std::unique_ptr<SynthEngine> engine;

    const PadParams* params = nullptr;
    int padIndex = 0;
    int chokeGroup = 0;

    // Amp envelope
    AHDSREnvelope ampEnv;

    // Pitch envelope — simple exponential decay in semitones
    float pitchEnvOutput = 0.0f;
    float pitchEnvCoeff = 0.0f;

    // Filter envelope — simple exponential decay from 1.0 to 0.0
    float filterEnvOutput = 0.0f;
    float filterEnvCoeff = 0.0f;
    float filterEnvAmount = 0.0f;
    float filterBaseCutoff = 8000.0f;
    bool filterEnabled = false;
    bool isNotchFilter = false;

    // SVF TPT filter
    juce::dsp::StateVariableTPTFilter<float> filter;
    int currentFilterType = 0;

    // Voice state
    float noteVelocity = 0.0f;

    // Choke fade
    bool isFading = false;
    float fadeGain = 1.0f;
    float fadeStep = 0.0f;

    // Voice age and PadBus routing
    uint64_t voiceAge = 0;
    PadBus* padBus = nullptr;
};
