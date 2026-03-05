#pragma once
#include "../SynthEngine.h"
#include "../NoiseGenerators.h"

class TurbineEngine : public SynthEngine
{
public:
    void prepare (double sr, int blockSize) override;
    void noteOn (float velocity) override;
    void noteOff() override;
    float processSample() override;
    void setParameter (int slot, float value) override;
    juce::String getParameterLabel (int slot) const override;
    bool isActive() const override;
    EngineType getType() const override { return EngineType::turbine; }

private:
    bool active = false;
    float vel = 0.0f;
    float params[6] = { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
    int sampleCounter = 0;
    int maxSamples = 0;

    // Whine oscillator
    float whinePhase = 0.0f;

    // Noise sources
    WhiteNoise noise;
    PinkNoise pinkNoise;

    // SVF bandpass states for blade-pass
    float bpState1 = 0.0f;
    float bpState2 = 0.0f;

    // Combustion LP state
    float combLpState = 0.0f;

    // Nozzle HP filter
    float nozzleHpState = 0.0f;
    float nozzleHpPrev = 0.0f;
};
