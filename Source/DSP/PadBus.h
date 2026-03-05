#pragma once
#include <juce_dsp/juce_dsp.h>
#include "Effects/Bitcrusher.h"

class PadBus
{
public:
    void prepare (double sampleRate, int samplesPerBlock);

    // Voice writes mono samples into the bus
    void addSample (int sampleIndex, float value);

    // Process the accumulated bus: saturation -> bitcrush -> pan/level -> write to output
    // Also writes to reverbSendBus/delaySendBus if provided
    void processBlock (juce::AudioBuffer<float>& output,
                       juce::AudioBuffer<float>* reverbSendBus,
                       juce::AudioBuffer<float>* delaySendBus,
                       int numSamples);

    // Clear internal buffer before each render cycle
    void clearBuffer (int numSamples);

    // Parameter setters — called from processBlock per-block
    void setSaturation (float amount);
    void setBitcrush (float amount);
    void setLevel (float dB);
    void setPan (float pan);
    void setReverbSend (float amount);
    void setDelaySend (float amount);

    float getReverbSend() const { return reverbSendLevel; }
    float getDelaySend() const { return delaySendLevel; }

    // Direct access to internal buffer for voice rendering
    float* getWritePointer() { return monoBuffer.data(); }

private:
    // Mono accumulation buffer
    std::vector<float> monoBuffer;
    int bufferSize = 0;

    // Effects
    Bitcrusher bitcrusher;

    // Parameters
    float saturationAmount = 0.0f;
    float bitcrushAmount = 0.0f;
    float levelGain = 1.0f;
    float panValue = 0.0f;       // -1 to +1
    float reverbSendLevel = 0.0f;
    float delaySendLevel = 0.0f;

    // Gain smoothing
    float prevGainL = 0.0f;
    float prevGainR = 0.0f;
};
