#pragma once
#include "../SynthEngine.h"
#include "../NoiseGenerators.h"

class PistonEngine : public SynthEngine
{
public:
    void prepare (double sr, int blockSize) override;
    void noteOn (float velocity) override;
    void noteOff() override;
    float processSample() override;
    void setParameter (int slot, float value) override;
    juce::String getParameterLabel (int slot) const override;
    bool isActive() const override;
    EngineType getType() const override { return EngineType::piston; }

private:
    float processPower();       // kick
    float processExhaust();     // snare
    float processIntake();      // hi-hat
    float processCompression(); // tom

    bool active = false;
    float vel = 0.0f;
    float params[6] = { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
    int sampleCounter = 0;
    int maxSamples = 0;

    // Oscillator
    float oscPhase = 0.0f;

    // Noise
    WhiteNoise noise;

    // Noise burst envelope
    float noiseBurstEnv = 0.0f;
    float noiseBurstDecay = 0.0f;

    // Comb filter for exhaust/snare
    static constexpr int kMaxCombDelay = 1024;
    float combBuffer[kMaxCombDelay] = {};
    int combWritePos = 0;
    float combDampState = 0.0f;

    // FM modulator for compression/tom
    float modPhase = 0.0f;

    // One-pole filter states
    float lpState = 0.0f;
    float hpState = 0.0f;
    float hpPrev = 0.0f;
};
