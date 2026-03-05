#include "TurbineEngine.h"
#include <cmath>

static constexpr float kPi = 3.14159265358979f;
static constexpr float kTwoPi = 2.0f * kPi;

void TurbineEngine::prepare (double sr, int)
{
    sampleRate = sr;
    auto seed = static_cast<uint32_t> (reinterpret_cast<uintptr_t> (this) & 0xFFFFFFFF);
    noise.seed (seed + 222);
    pinkNoise.seed (seed + 333);
}

void TurbineEngine::noteOn (float velocity)
{
    vel = velocity;
    whinePhase = 0.0f;
    sampleCounter = 0;
    maxSamples = static_cast<int> (sampleRate * 10.0);
    active = true;

    bpState1 = 0.0f;
    bpState2 = 0.0f;
    combLpState = 0.0f;
    nozzleHpState = 0.0f;
    nozzleHpPrev = 0.0f;
}

void TurbineEngine::noteOff() {}

float TurbineEngine::processSample()
{
    if (! active) return 0.0f;

    // ====== Layer 1: Blade-pass noise (bandpass filtered white noise) ======
    // Spool (ep0) -> blade-pass frequency: 200-8000 Hz
    float bladeFreq = 200.0f + params[0] * 7800.0f;
    bladeFreq *= getPitchMultiplier();

    // Stages (ep1) -> BPF Q: more stages = narrower, more resonant
    float stages = 1.0f + params[1] * 7.0f;
    float bpQ = 1.0f + stages * 2.0f;

    // SVF bandpass
    float w = kTwoPi * bladeFreq / static_cast<float> (sampleRate);
    if (w > 3.0f) w = 3.0f; // stability clamp
    float q = 1.0f / bpQ;
    float n = noise.nextSample();
    bpState2 += w * bpState1;
    float hp = n - bpState2 - q * bpState1;
    bpState1 += w * hp;
    float bladeNoise = bpState1;

    // ====== Layer 2: Combustion noise (LP filtered pink noise) ======
    // Combustion (ep2) -> noise level
    float combustionLevel = params[2];

    // Bypass (ep3) -> LP cutoff: higher bypass = more HF content
    float lpCutoff = 500.0f + params[3] * 8000.0f;
    float lpAlpha = kTwoPi * lpCutoff / (kTwoPi * lpCutoff + static_cast<float> (sampleRate));
    float pn = pinkNoise.nextSample();
    combLpState += (pn - combLpState) * lpAlpha;
    float combustion = combLpState * combustionLevel;

    // ====== Layer 3: Compressor whine (sine at blade-pass freq) ======
    // Whine (ep5) -> level
    float whineLevel = params[5];
    float whine = std::sin (whinePhase) * whineLevel;
    whinePhase += kTwoPi * bladeFreq / static_cast<float> (sampleRate);
    if (whinePhase > kTwoPi) whinePhase -= kTwoPi;

    // ====== Mix and nozzle filter ======
    float output = bladeNoise * 0.5f + combustion * 0.4f + whine * 0.3f;

    // Nozzle (ep4) -> HP filter for exhaust character
    float nozzleCutoff = 100.0f + params[4] * 4000.0f;
    float nozzleAlpha = 1.0f / (1.0f + kTwoPi * nozzleCutoff / static_cast<float> (sampleRate));
    float nozzleHp = nozzleAlpha * (nozzleHpState + output - nozzleHpPrev);
    nozzleHpPrev = output;
    nozzleHpState = nozzleHp;

    // Nozzle mix: blend direct and HP filtered
    float nozzleMix = params[4];
    output = output * (1.0f - nozzleMix * 0.5f) + nozzleHp * nozzleMix * 0.5f;

    if (++sampleCounter >= maxSamples)
        active = false;

    return output * vel * 0.5f;
}

void TurbineEngine::setParameter (int slot, float value)
{
    if (slot >= 0 && slot < 6) params[slot] = value;
}

juce::String TurbineEngine::getParameterLabel (int slot) const
{
    static const char* labels[] = { "Spool", "Stages", "Combustion", "Bypass", "Nozzle", "Whine" };
    if (slot >= 0 && slot < 6) return labels[slot];
    return {};
}

bool TurbineEngine::isActive() const { return active; }
