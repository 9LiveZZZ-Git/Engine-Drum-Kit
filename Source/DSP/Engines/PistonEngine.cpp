#include "PistonEngine.h"
#include <cmath>
#include <algorithm>

static constexpr float kPi = 3.14159265358979f;
static constexpr float kTwoPi = 2.0f * kPi;

void PistonEngine::prepare (double sr, int)
{
    sampleRate = sr;
    noise.seed (static_cast<uint32_t> (reinterpret_cast<uintptr_t> (this) & 0xFFFFFFFF));
}

void PistonEngine::noteOn (float velocity)
{
    vel = velocity;
    oscPhase = 0.0f;
    modPhase = 0.0f;
    sampleCounter = 0;
    maxSamples = static_cast<int> (sampleRate * 10.0);
    active = true;

    // Noise burst length depends on stroke type
    noiseBurstEnv = 1.0f;
    float burstMs = 3.0f;

    switch (stroke)
    {
        case StrokeType::power:       burstMs = 1.0f + params[4] * 4.0f; break;   // 1-5ms
        case StrokeType::exhaust:     burstMs = 5.0f + params[4] * 45.0f; break;  // 5-50ms
        case StrokeType::intake:      burstMs = 10.0f + params[1] * 190.0f; break; // 10-200ms
        case StrokeType::compression: burstMs = 2.0f + params[4] * 8.0f; break;   // 2-10ms
    }

    float burstSamples = static_cast<float> (sampleRate) * burstMs * 0.001f;
    noiseBurstDecay = (burstSamples > 0.0f)
                    ? std::exp (-std::log (1000.0f) / burstSamples)
                    : 0.0f;

    // Clear comb filter
    std::fill (std::begin (combBuffer), std::end (combBuffer), 0.0f);
    combWritePos = 0;
    combDampState = 0.0f;

    // Clear filter states
    lpState = 0.0f;
    hpState = 0.0f;
    hpPrev = 0.0f;
}

void PistonEngine::noteOff() {}

float PistonEngine::processSample()
{
    if (! active) return 0.0f;

    float sample = 0.0f;

    switch (stroke)
    {
        case StrokeType::power:       sample = processPower(); break;
        case StrokeType::exhaust:     sample = processExhaust(); break;
        case StrokeType::intake:      sample = processIntake(); break;
        case StrokeType::compression: sample = processCompression(); break;
    }

    // Advance noise burst envelope
    noiseBurstEnv *= noiseBurstDecay;

    if (++sampleCounter >= maxSamples)
        active = false;

    return sample;
}

// Kick: sine body with waveshaper drive + noise transient
float PistonEngine::processPower()
{
    // Bore (ep0) -> base frequency: 40-160 Hz
    float baseFreq = 40.0f + params[0] * 120.0f;
    float freq = baseFreq * getPitchMultiplier();

    // Sine body
    float body = std::sin (oscPhase);
    oscPhase += kTwoPi * freq / static_cast<float> (sampleRate);
    if (oscPhase > kTwoPi) oscPhase -= kTwoPi;

    // Compression (ep2) -> waveshaper drive: 1-11
    float drive = 1.0f + params[2] * 10.0f;
    float tanhDrive = std::tanh (drive);
    body = std::tanh (body * drive) / (tanhDrive + 1e-7f);

    // Noise transient
    float noiseSample = noise.nextSample() * noiseBurstEnv;

    // Stroke (ep1) -> transient/body mix: more stroke = more click
    float noiseMix = 0.1f + params[1] * 0.4f;

    // Cylinders (ep5) -> density: adds harmonics + noise
    float cylDensity = 1.0f + params[5] * 0.5f;
    noiseSample *= (1.0f + params[5] * 2.0f);

    return (body * (1.0f - noiseMix) + noiseSample * noiseMix) * vel * 0.7f * cylDensity;
}

// Snare: noise through comb filter (pipe resonance) + sine body
float PistonEngine::processExhaust()
{
    // Bore (ep0) -> comb frequency: 200-2000 Hz
    float combFreq = 200.0f + params[0] * 1800.0f;
    combFreq *= getPitchMultiplier();

    int delaySamples = static_cast<int> (static_cast<float> (sampleRate) / combFreq);
    if (delaySamples < 1) delaySamples = 1;
    if (delaySamples >= kMaxCombDelay) delaySamples = kMaxCombDelay - 1;

    // Stroke (ep1) -> feedback: 0.3-0.9
    float feedback = 0.3f + params[1] * 0.6f;

    // Compression (ep2) -> damping coefficient: 0.3-0.9
    float dampCoeff = 0.3f + params[2] * 0.6f;

    // Read from comb buffer
    int readPos = combWritePos - delaySamples;
    if (readPos < 0) readPos += kMaxCombDelay;
    float delayed = combBuffer[readPos];

    // Damping: one-pole LP in feedback path
    combDampState += (delayed - combDampState) * dampCoeff;

    // Noise input with burst envelope
    float noiseIn = noise.nextSample() * noiseBurstEnv;

    // Comb filter
    float combOut = noiseIn + combDampState * feedback;

    // Write to buffer
    combBuffer[combWritePos] = combOut;
    combWritePos = (combWritePos + 1) % kMaxCombDelay;

    // Tonal body (sine at lower frequency)
    float bodyFreq = (100.0f + params[0] * 200.0f) * getPitchMultiplier();
    float body = std::sin (oscPhase) * 0.3f;
    oscPhase += kTwoPi * bodyFreq / static_cast<float> (sampleRate);
    if (oscPhase > kTwoPi) oscPhase -= kTwoPi;

    // RPM (ep3) -> brightness via LP filter
    float lpCoeff = 0.1f + params[3] * 0.8f;
    lpState += (combOut - lpState) * lpCoeff;

    // Cylinders (ep5) -> adds noise density
    float cylScale = 1.0f + params[5] * 0.3f;

    return (lpState * 0.6f + body * 0.4f) * vel * 0.7f * cylScale;
}

// Hi-hat: metallic noise through HP filter + click transient
float PistonEngine::processIntake()
{
    // Bore (ep0) -> HP cutoff: 4000-16000 Hz
    float cutoff = 4000.0f + params[0] * 12000.0f;
    cutoff *= getPitchMultiplier();

    // One-pole HP coefficient
    float alpha = 1.0f / (1.0f + kTwoPi * cutoff / static_cast<float> (sampleRate));

    // White noise
    float n = noise.nextSample();

    // HP filter
    float hp = alpha * (hpState + n - hpPrev);
    hpPrev = n;
    hpState = hp;

    // Compression (ep2) -> resonance feedback
    float reso = params[2] * 0.8f;
    hp += lpState * reso;
    lpState += (hp - lpState) * 0.1f;

    // Click transient (first ~1ms)
    float click = (sampleCounter < static_cast<int> (sampleRate * 0.001f)) ? 0.5f : 0.0f;

    // RPM (ep3) -> click intensity
    click *= (0.5f + params[3] * 0.5f);

    return (hp * noiseBurstEnv + click) * vel * 0.5f;
}

// Tom: FM synthesis with decaying modulation index
float PistonEngine::processCompression()
{
    // Bore (ep0) -> carrier frequency: 60-400 Hz
    float carrierFreq = 60.0f + params[0] * 340.0f;
    carrierFreq *= getPitchMultiplier();

    // RPM (ep3) -> modulator frequency ratio: 1.0-8.0
    float modRatio = 1.0f + params[3] * 7.0f;
    float modFreq = carrierFreq * modRatio;

    // Compression (ep2) -> modulation index: 0-10
    float baseModIndex = params[2] * 10.0f;

    // Valve Timing (ep4) -> mod index decay: 20-320ms
    float modDecayMs = 20.0f + params[4] * 300.0f;
    float modDecaySamples = static_cast<float> (sampleRate) * modDecayMs * 0.001f;
    float modIndexEnv = std::exp (-static_cast<float> (sampleCounter) * std::log (1000.0f) / modDecaySamples);
    float currentModIndex = baseModIndex * modIndexEnv;

    // FM synthesis
    float modulator = std::sin (modPhase) * currentModIndex;
    float carrier = std::sin (oscPhase + modulator);

    // Advance oscillator phases
    oscPhase += kTwoPi * carrierFreq / static_cast<float> (sampleRate);
    modPhase += kTwoPi * modFreq / static_cast<float> (sampleRate);
    if (oscPhase > kTwoPi) oscPhase -= kTwoPi;
    if (modPhase > kTwoPi) modPhase -= kTwoPi;

    // Stroke (ep1) -> noise transient level
    float noiseLevel = params[1] * 0.15f;
    float noiseSample = noise.nextSample() * noiseBurstEnv * noiseLevel;

    // Cylinders (ep5) -> harmonic density
    float cylScale = 1.0f + params[5] * 0.3f;

    return (carrier + noiseSample) * vel * 0.6f * cylScale;
}

void PistonEngine::setParameter (int slot, float value)
{
    if (slot >= 0 && slot < 6) params[slot] = value;
}

juce::String PistonEngine::getParameterLabel (int slot) const
{
    static const char* labels[] = { "Bore", "Stroke", "Compression", "RPM", "Valve Timing", "Cylinders" };
    if (slot >= 0 && slot < 6) return labels[slot];
    return {};
}

bool PistonEngine::isActive() const { return active; }
