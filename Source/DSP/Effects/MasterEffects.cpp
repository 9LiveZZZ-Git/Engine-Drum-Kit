#include "MasterEffects.h"

void MasterEffects::prepare (double sr, int block)
{
    sampleRate = sr;
    juce::dsp::ProcessSpec spec { sr, static_cast<juce::uint32> (block), 2 };

    compressor.prepare (spec);

    // EQ: prepare filters and initialize with flat response (0 dB gain = unity)
    eqLow.prepare (spec);
    eqMid.prepare (spec);
    eqHigh.prepare (spec);
    *eqLow.state  = *juce::dsp::IIR::Coefficients<float>::makeLowShelf  (sr, 200.0f,  0.707f, 1.0f);
    *eqMid.state  = *juce::dsp::IIR::Coefficients<float>::makePeakFilter (sr, 1000.0f, 0.707f, 1.0f);
    *eqHigh.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf (sr, 3000.0f, 0.707f, 1.0f);

    // Reverb: set 100% wet since we process send bus only
    reverb.prepare (spec);
    juce::dsp::Reverb::Parameters rp;
    rp.roomSize  = 0.3f;
    rp.damping   = 0.5f;
    rp.wetLevel  = 1.0f;
    rp.dryLevel  = 0.0f;
    reverb.setParameters (rp);

    delayLine.prepare (spec);
    delayLine.setMaximumDelayInSamples (static_cast<int> (sr * 2.0 + 1));
    delayLine.reset();

    limiter.prepare (spec);

    // Reset cached EQ values to force coefficient update on first call
    eqLowGain  = 0.0f;
    eqMidGain  = 0.0f;
    eqHighGain = 0.0f;
}

void MasterEffects::process (juce::AudioBuffer<float>& buffer,
                             juce::AudioBuffer<float>& reverbSendBus,
                             juce::AudioBuffer<float>& delaySendBus)
{
    int numSamples = buffer.getNumSamples();
    int numChannels = buffer.getNumChannels();

    // 1. Compressor
    {
        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        compressor.process (ctx);
    }

    // 2. 3-Band EQ
    {
        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        eqLow.process (ctx);
        eqMid.process (ctx);
        eqHigh.process (ctx);
    }

    // 3. Reverb return — apply reverb to send bus, mix into output
    {
        juce::dsp::AudioBlock<float> reverbBlock (reverbSendBus);
        juce::dsp::ProcessContextReplacing<float> reverbCtx (reverbBlock);
        reverb.process (reverbCtx);

        for (int ch = 0; ch < numChannels; ++ch)
            buffer.addFrom (ch, 0, reverbSendBus, ch, 0, numSamples, reverbMix);
    }

    // 4. Delay return — per-sample with feedback
    {
        float delaySamples = delayTimeMs * static_cast<float> (sampleRate) * 0.001f;
        delayLine.setDelay (delaySamples);

        for (int i = 0; i < numSamples; ++i)
        {
            for (int ch = 0; ch < numChannels; ++ch)
            {
                float input = delaySendBus.getSample (ch, i);
                float delayed = delayLine.popSample (ch);
                delayLine.pushSample (ch, input + delayed * delayFeedback);
                buffer.addSample (ch, i, delayed * delayMix);
            }
        }
    }

    // 5. Limiter
    {
        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        limiter.process (ctx);
    }

    // 6. Master gain
    buffer.applyGain (masterGain);
}

void MasterEffects::setCompressor (float t, float r, float a, float rel)
{
    compressor.setThreshold (t);
    compressor.setRatio (r);
    compressor.setAttack (a);
    compressor.setRelease (rel);
}

void MasterEffects::setEQ (float low, float mid, float high)
{
    if (sampleRate <= 0.0) return;

    // Only recompute coefficients when values change
    // Note: make* helpers allocate briefly — acceptable since EQ changes are infrequent
    if (low != eqLowGain)
    {
        eqLowGain = low;
        float gain = juce::Decibels::decibelsToGain (low);
        *eqLow.state = *juce::dsp::IIR::Coefficients<float>::makeLowShelf (
            sampleRate, 200.0f, 0.707f, gain);
    }

    if (mid != eqMidGain)
    {
        eqMidGain = mid;
        float gain = juce::Decibels::decibelsToGain (mid);
        *eqMid.state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter (
            sampleRate, 1000.0f, 0.707f, gain);
    }

    if (high != eqHighGain)
    {
        eqHighGain = high;
        float gain = juce::Decibels::decibelsToGain (high);
        *eqHigh.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf (
            sampleRate, 3000.0f, 0.707f, gain);
    }
}

void MasterEffects::setReverb (float s, float d, float mix)
{
    juce::dsp::Reverb::Parameters p;
    p.roomSize  = s;
    p.damping   = d;
    p.wetLevel  = 1.0f;   // fully wet — send bus is pure send signal
    p.dryLevel  = 0.0f;
    reverb.setParameters (p);
    reverbMix = mix;
}

void MasterEffects::setDelay (float timeMs, float feedback, float mix)
{
    delayTimeMs   = timeMs;
    delayFeedback = feedback;
    delayMix      = mix;
}

void MasterEffects::setLimiter (float c)
{
    limiter.setThreshold (c);
}

void MasterEffects::setMasterLevel (float dB)
{
    masterGain = juce::Decibels::decibelsToGain (dB);
}
