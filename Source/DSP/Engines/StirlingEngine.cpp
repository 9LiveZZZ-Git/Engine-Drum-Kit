#include "StirlingEngine.h"
#include <cmath>

static constexpr float kPi = 3.14159265358979f;
static constexpr float kTwoPi = 2.0f * kPi;

void StirlingEngine::prepare (double sr, int)
{
    sampleRate = sr;
    noise.seed (static_cast<uint32_t> (reinterpret_cast<uintptr_t> (this) & 0xFFFFFFFF) + 444);
}

void StirlingEngine::noteOn (float velocity)
{
    vel = velocity;
    mechPhase = 0.0f;
    prevMechSin = 0.0f;
    sampleCounter = 0;
    maxSamples = static_cast<int> (sampleRate * 10.0);
    active = true;
    lpState = 0.0f;
}

void StirlingEngine::noteOff() {}

float StirlingEngine::processSample()
{
    if (! active) return 0.0f;

    // Displacement (ep2) -> base mechanism frequency: 40-240 Hz
    float baseFreq = 40.0f + params[2] * 200.0f;
    baseFreq *= getPitchMultiplier();

    // Temperature differential (ep0 Hot - ep1 Cold) -> energy/amplitude
    float tempDiff = params[0] - params[1];
    float energy = std::abs (tempDiff);

    // Mechanism type (ep4): 0-0.33 alpha, 0.33-0.67 beta, 0.67-1.0 gamma
    float mechType = params[4];

    // Regenerator (ep3) -> harmonic rolloff (higher = fewer harmonics)
    float regenEff = params[3];

    // ====== Displacement oscillator with harmonics ======
    float mechSin = std::sin (mechPhase);
    float harm2 = std::sin (mechPhase * 2.0f);
    float harm3 = std::sin (mechPhase * 3.0f);

    float output;

    if (mechType < 0.33f)
    {
        // Alpha: clear tonal — strong fundamental + moderate 2nd harmonic
        float harmLevel = 1.0f - regenEff * 0.5f;
        output = mechSin * 0.8f + harm2 * 0.2f * harmLevel;
    }
    else if (mechType < 0.67f)
    {
        // Beta: softest — almost pure fundamental
        float harmLevel = 1.0f - regenEff;
        output = mechSin * 0.95f + harm2 * 0.05f * harmLevel;
    }
    else
    {
        // Gamma: most complex — fundamental + 2nd + 3rd
        float harmLevel = 1.0f - regenEff * 0.7f;
        output = mechSin * 0.6f + harm2 * 0.25f * harmLevel + harm3 * 0.15f * harmLevel;
    }

    // Temperature amplitude modulation
    output *= 0.3f + energy * 0.7f;

    // ====== Mechanical click transients at zero-crossings ======
    float click = 0.0f;
    if ((prevMechSin >= 0.0f && mechSin < 0.0f) || (prevMechSin < 0.0f && mechSin >= 0.0f))
    {
        click = noise.nextSample() * 0.3f * (0.2f + energy);
    }
    prevMechSin = mechSin;

    // Advance mechanism phase
    mechPhase += kTwoPi * baseFreq / static_cast<float> (sampleRate);
    if (mechPhase > kTwoPi) mechPhase -= kTwoPi;

    // Pressure (ep5) -> LP filter for density/warmth
    float pressureCoeff = 0.1f + params[5] * 0.85f;
    lpState += (output + click - lpState) * pressureCoeff;

    if (++sampleCounter >= maxSamples)
        active = false;

    return lpState * vel * 0.5f;
}

void StirlingEngine::setParameter (int slot, float value)
{
    if (slot >= 0 && slot < 6) params[slot] = value;
}

juce::String StirlingEngine::getParameterLabel (int slot) const
{
    static const char* labels[] = { "Hot Temp", "Cold Temp", "Displacement", "Regenerator", "Mechanism", "Pressure" };
    if (slot >= 0 && slot < 6) return labels[slot];
    return {};
}

bool StirlingEngine::isActive() const { return active; }
