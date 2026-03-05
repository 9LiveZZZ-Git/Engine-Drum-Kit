#pragma once
#include <cstdint>

// xorshift32 white noise — fast PRNG suitable for audio thread
class WhiteNoise
{
public:
    void seed (uint32_t s) { state = s ? s : 1; }

    float nextSample()
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<float> (static_cast<int32_t> (state)) * (1.0f / 2147483648.0f);
    }

    void reset() { state = 1; }

private:
    uint32_t state = 1;
};

// Paul Kellet 6-stage approximation — -3 dB/octave rolloff
class PinkNoise
{
public:
    void seed (uint32_t s) { white.seed (s); }

    float nextSample()
    {
        float w = white.nextSample();
        b0 = 0.99886f * b0 + w * 0.0555179f;
        b1 = 0.99332f * b1 + w * 0.0750759f;
        b2 = 0.96900f * b2 + w * 0.1538520f;
        b3 = 0.86650f * b3 + w * 0.3104856f;
        b4 = 0.55000f * b4 + w * 0.5329522f;
        b5 = -0.7616f * b5 - w * 0.0168980f;
        float pink = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362f;
        b6 = w * 0.115926f;
        return pink * 0.11f;
    }

    void reset()
    {
        b0 = b1 = b2 = b3 = b4 = b5 = b6 = 0.0f;
    }

private:
    WhiteNoise white;
    float b0 = 0.0f, b1 = 0.0f, b2 = 0.0f;
    float b3 = 0.0f, b4 = 0.0f, b5 = 0.0f, b6 = 0.0f;
};

// One-pole lowpass on white noise — -6 dB/octave rolloff
class BrownNoise
{
public:
    void seed (uint32_t s) { white.seed (s); }

    float nextSample()
    {
        float w = white.nextSample();
        output += (w - output) * 0.02f;
        return output * 3.5f;
    }

    void reset() { output = 0.0f; }

private:
    WhiteNoise white;
    float output = 0.0f;
};
