#pragma once
#include <juce_dsp/juce_dsp.h>

class MasterEffects
{
public:
    void prepare (double sampleRate, int samplesPerBlock);

    // Consolidated processing: comp → EQ → reverb return → delay return → limiter → gain
    void process (juce::AudioBuffer<float>& buffer,
                  juce::AudioBuffer<float>& reverbSendBus,
                  juce::AudioBuffer<float>& delaySendBus);

    // Parameter setters (called from processBlock)
    void setCompressor (float thresh, float ratio, float attack, float release);
    void setEQ (float lowdB, float middB, float highdB);
    void setReverb (float size, float damp, float mix);
    void setDelay (float timeMs, float feedback, float mix);
    void setLimiter (float ceiling);
    void setMasterLevel (float dB);

private:
    double sampleRate = 44100.0;

    // Compressor
    juce::dsp::Compressor<float> compressor;

    // 3-Band EQ — low shelf (200 Hz), mid peak (1 kHz), high shelf (3 kHz)
    using StereoIIR = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>,
                                                      juce::dsp::IIR::Coefficients<float>>;
    StereoIIR eqLow, eqMid, eqHigh;
    float eqLowGain  = 0.0f;
    float eqMidGain  = 0.0f;
    float eqHighGain = 0.0f;

    // Reverb
    juce::dsp::Reverb reverb;
    float reverbMix = 0.15f;

    // Delay — stereo delay line, max 2s at 96 kHz
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLine { 192001 };
    float delayTimeMs   = 250.0f;
    float delayFeedback = 0.3f;
    float delayMix      = 0.0f;

    // Limiter
    juce::dsp::Limiter<float> limiter;

    // Master level
    float masterGain = 1.0f;
};
