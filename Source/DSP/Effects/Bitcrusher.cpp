#include "Bitcrusher.h"
#include <cmath>

void Bitcrusher::prepare (double sr) { sampleRate = sr; }

float Bitcrusher::process (float sample)
{
    if (amount < 0.01f) return sample;

    int holdLen = static_cast<int> (1.0f + amount * 32.0f);
    if (++holdCounter >= holdLen) { holdSample = sample; holdCounter = 0; }

    int bits = static_cast<int> (16.0f - amount * 12.0f);
    float scale = std::pow (2.0f, static_cast<float> (bits));
    return std::round (holdSample * scale) / scale;
}

void Bitcrusher::setAmount (float a) { amount = a; }
