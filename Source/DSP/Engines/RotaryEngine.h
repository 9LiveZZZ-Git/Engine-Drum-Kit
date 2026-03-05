#pragma once
#include "../SynthEngine.h"
#include "../NoiseGenerators.h"

class RotaryEngine : public SynthEngine
{
public:
    void prepare (double sr, int blockSize) override;
    void noteOn (float velocity) override;
    void noteOff() override;
    float processSample() override;
    void setParameter (int slot, float value) override;
    juce::String getParameterLabel (int slot) const override;
    bool isActive() const override;
    EngineType getType() const override { return EngineType::rotary; }

private:
    bool active = false;
    float vel = 0.0f;
    float params[6] = { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
    int sampleCounter = 0;
    int maxSamples = 0;

    // 3 rotor face oscillators
    float facePhase[3] = {};

    // Noise for apex seal
    WhiteNoise noise;

    // LP filter state
    float lpState = 0.0f;
};
