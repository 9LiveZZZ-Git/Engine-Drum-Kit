#include "RotaryEngine.h"
#include <cmath>

static constexpr float kPi = 3.14159265358979f;
static constexpr float kTwoPi = 2.0f * kPi;

void RotaryEngine::prepare (double sr, int)
{
    sampleRate = sr;
    noise.seed (static_cast<uint32_t> (reinterpret_cast<uintptr_t> (this) & 0xFFFFFFFF) + 111);
}

void RotaryEngine::noteOn (float velocity)
{
    vel = velocity;
    sampleCounter = 0;
    maxSamples = static_cast<int> (sampleRate * 10.0);
    active = true;

    // Stagger face phases at 120 degrees
    for (int f = 0; f < 3; ++f)
        facePhase[f] = kTwoPi * static_cast<float> (f) / 3.0f;

    lpState = 0.0f;
}

void RotaryEngine::noteOff() {}

float RotaryEngine::processSample()
{
    if (! active) return 0.0f;

    // Chamber Size (ep0) -> base frequency: 60-360 Hz
    float baseFreq = 60.0f + params[0] * 300.0f;
    baseFreq *= getPitchMultiplier();

    // Eccentricity (ep1) -> frequency modulation depth
    float eccDepth = params[1] * 0.2f;

    // Rotors (ep4): 1-3, more rotors = denser
    int numRotors = 1 + static_cast<int> (params[4] * 2.0f);

    float output = 0.0f;
    float invRotors = 1.0f / static_cast<float> (numRotors);

    for (int face = 0; face < numRotors; ++face)
    {
        // Eccentricity modulates pitch per-face
        float modFreq = baseFreq * (1.0f + eccDepth * std::sin (facePhase[face] * 0.25f));

        // Fundamental + 2nd harmonic for buzzy character
        float osc = std::sin (facePhase[face]) * 0.7f
                   + std::sin (facePhase[face] * 2.0f) * 0.3f;

        // Advance phase
        facePhase[face] += kTwoPi * modFreq / static_cast<float> (sampleRate);
        if (facePhase[face] > kTwoPi) facePhase[face] -= kTwoPi;

        output += osc * invRotors;
    }

    // Apex seal noise (ep2): noise modulated by oscillator amplitude
    float sealNoise = noise.nextSample() * params[2] * 0.3f * (std::abs (output) + 0.1f);
    output += sealNoise;

    // Port Timing (ep3) -> LP filter controls brightness
    float lpCoeff = 0.05f + params[3] * 0.9f;
    lpState += (output - lpState) * lpCoeff;

    // RPM (ep5) -> overall tonal character (subtle pitch detune)
    float rpmDetune = 1.0f + (params[5] - 0.5f) * 0.02f;
    lpState *= rpmDetune;

    if (++sampleCounter >= maxSamples)
        active = false;

    return lpState * vel * 0.5f;
}

void RotaryEngine::setParameter (int slot, float value)
{
    if (slot >= 0 && slot < 6) params[slot] = value;
}

juce::String RotaryEngine::getParameterLabel (int slot) const
{
    static const char* labels[] = { "Chamber Size", "Eccentricity", "Seal Tightness", "Port Timing", "Rotors", "RPM" };
    if (slot >= 0 && slot < 6) return labels[slot];
    return {};
}

bool RotaryEngine::isActive() const { return active; }
