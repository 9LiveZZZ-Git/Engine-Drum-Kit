#pragma once
#include "../SynthEngine.h"
#include "../NoiseGenerators.h"

class StirlingEngine : public SynthEngine
{
public:
    void prepare (double sr, int blockSize) override;
    void noteOn (float velocity) override;
    void noteOff() override;
    float processSample() override;
    void setParameter (int slot, float value) override;
    juce::String getParameterLabel (int slot) const override;
    bool isActive() const override;
    EngineType getType() const override { return EngineType::stirling; }

private:
    bool active = false;
    float vel = 0.0f;
    float params[6] = { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
    int sampleCounter = 0;
    int maxSamples = 0;

    // Mechanism oscillator
    float mechPhase = 0.0f;
    float prevMechSin = 0.0f;

    // Noise for mechanical clicks
    WhiteNoise noise;

    // LP filter state
    float lpState = 0.0f;
};
