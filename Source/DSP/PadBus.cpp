#include "PadBus.h"
#include <cmath>

static constexpr float kPi = 3.14159265358979f;

void PadBus::prepare (double sampleRate, int samplesPerBlock)
{
    bufferSize = samplesPerBlock;
    monoBuffer.resize (static_cast<size_t> (samplesPerBlock), 0.0f);
    bitcrusher.prepare (sampleRate);
    prevGainL = 0.0f;
    prevGainR = 0.0f;
}

void PadBus::addSample (int sampleIndex, float value)
{
    if (sampleIndex >= 0 && sampleIndex < static_cast<int> (monoBuffer.size()))
        monoBuffer[static_cast<size_t> (sampleIndex)] += value;
}

void PadBus::clearBuffer (int numSamples)
{
    // Handle oversized blocks from hosts that exceed prepareToPlay size
    if (numSamples > static_cast<int> (monoBuffer.size()))
        monoBuffer.resize (static_cast<size_t> (numSamples), 0.0f);

    int count = std::min (numSamples, static_cast<int> (monoBuffer.size()));
    std::fill (monoBuffer.begin(), monoBuffer.begin() + count, 0.0f);
}

void PadBus::processBlock (juce::AudioBuffer<float>& output,
                           juce::AudioBuffer<float>* reverbSendBus,
                           juce::AudioBuffer<float>* delaySendBus,
                           int numSamples)
{
    int count = std::min (numSamples, static_cast<int> (monoBuffer.size()));

    // Equal-power pan: cosine law
    // pan -1 = full left, 0 = center, +1 = full right
    float angle = (panValue + 1.0f) * 0.5f * kPi * 0.5f; // 0 to pi/2
    float targetGainL = std::cos (angle) * levelGain;
    float targetGainR = std::sin (angle) * levelGain;

    // Gain smoothing step
    float gainStepL = (targetGainL - prevGainL) / static_cast<float> (count > 0 ? count : 1);
    float gainStepR = (targetGainR - prevGainR) / static_cast<float> (count > 0 ? count : 1);
    float gainL = prevGainL;
    float gainR = prevGainR;

    for (int i = 0; i < count; ++i)
    {
        float sample = monoBuffer[static_cast<size_t> (i)];

        // Saturation (tanh waveshaper)
        if (saturationAmount > 0.01f)
        {
            float drive = 1.0f + saturationAmount * 9.0f; // 1x to 10x
            float driven = std::tanh (sample * drive);
            // Mix dry/wet based on amount
            sample = sample * (1.0f - saturationAmount) + driven * saturationAmount;
        }

        // Bitcrusher
        if (bitcrushAmount > 0.01f)
            sample = bitcrusher.process (sample);

        // Send to reverb/delay buses (pre-pan, pre-level)
        if (reverbSendBus != nullptr && reverbSendLevel > 0.001f)
        {
            float sendSample = sample * reverbSendLevel;
            for (int ch = 0; ch < reverbSendBus->getNumChannels(); ++ch)
                reverbSendBus->addSample (ch, i, sendSample);
        }

        if (delaySendBus != nullptr && delaySendLevel > 0.001f)
        {
            float sendSample = sample * delaySendLevel;
            for (int ch = 0; ch < delaySendBus->getNumChannels(); ++ch)
                delaySendBus->addSample (ch, i, sendSample);
        }

        // Apply pan and level, write to stereo output
        gainL += gainStepL;
        gainR += gainStepR;

        if (output.getNumChannels() >= 2)
        {
            output.addSample (0, i, sample * gainL);
            output.addSample (1, i, sample * gainR);
        }
        else if (output.getNumChannels() >= 1)
        {
            output.addSample (0, i, sample * (gainL + gainR) * 0.5f);
        }
    }

    prevGainL = targetGainL;
    prevGainR = targetGainR;
}

void PadBus::setSaturation (float a) { saturationAmount = a; }
void PadBus::setBitcrush (float a) { bitcrushAmount = a; bitcrusher.setAmount (a); }
void PadBus::setLevel (float dB) { levelGain = juce::Decibels::decibelsToGain (dB); }
void PadBus::setPan (float p) { panValue = p; }
void PadBus::setReverbSend (float a) { reverbSendLevel = a; }
void PadBus::setDelaySend (float a) { delaySendLevel = a; }
