#pragma once
#include <juce_core/juce_core.h>
#include <cmath>

enum class EngineType { piston, rotary, turbine, stirling };
enum class StrokeType { intake, compression, power, exhaust };

class SynthEngine
{
public:
    virtual ~SynthEngine() = default;
    virtual void prepare (double sampleRate, int samplesPerBlock) = 0;
    virtual void noteOn (float velocity) = 0;
    virtual void noteOff() = 0;
    virtual float processSample() = 0;
    virtual void setParameter (int slot, float value) = 0;   // ep0-ep5
    virtual juce::String getParameterLabel (int slot) const = 0;
    virtual bool isActive() const = 0;
    virtual EngineType getType() const = 0;

    // Block processing for inner-loop optimization.
    // Default calls processSample() in a loop.
    // Engines override for branch-free inner loops.
    virtual void processBlock (float* output, int numSamples)
    {
        for (int i = 0; i < numSamples; ++i)
            output[i] = processSample();
    }

    void setStrokeType (StrokeType s) { stroke = s; }
    StrokeType getStrokeType() const { return stroke; }

    // Pitch control — set from DrumVoice per-sample
    void setTuneSemitones (float semitones) { tuneRatio = std::exp2 (semitones / 12.0f); }
    void setPitchRatio (float ratio) { pitchRatio = ratio; }
    float getPitchMultiplier() const { return tuneRatio * pitchRatio; }

protected:
    StrokeType stroke = StrokeType::power;
    double sampleRate = 44100.0;
    float tuneRatio = 1.0f;
    float pitchRatio = 1.0f;
};

// Factory — defined in SynthEngine.cpp
std::unique_ptr<SynthEngine> createEngine (EngineType type);
