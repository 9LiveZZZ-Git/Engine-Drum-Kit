#pragma once
#include <cmath>

// Custom AHDSR envelope with one-pole exponential segments.
// States: Idle -> Attack -> Hold -> Decay -> Sustain -> Release -> Idle
// Each stage uses output = base + output * coeff (one multiply-add per sample).
// The targetRatio constants control exponential curvature.

class AHDSREnvelope
{
public:
    enum class State { idle, attack, hold, decay, sustain, release };

    void setSampleRate (double sr) { sampleRate = sr; }

    void setParameters (float attackMs, float holdMs, float decayMs,
                        float sustainLevel, float releaseMs)
    {
        attackTime = attackMs;
        holdTime = holdMs;
        decayTime = decayMs;
        sustain = sustainLevel < 0.0f ? 0.0f : (sustainLevel > 1.0f ? 1.0f : sustainLevel);
        releaseTime = releaseMs;
    }

    void trigger()
    {
        state = State::attack;
        holdCounter = 0;

        attackCoeff = calcCoeff (attackTime, kAttackRatio);
        attackBase = (1.0f + kAttackRatio) * (1.0f - attackCoeff);

        decayCoeff = calcCoeff (decayTime, kDecayRatio);
        decayBase = (sustain - kDecayRatio) * (1.0f - decayCoeff);

        holdSamples = static_cast<int> (sampleRate * holdTime * 0.001);

        releaseCoeff = calcCoeff (releaseTime, kReleaseRatio);
        releaseBase = -kReleaseRatio * (1.0f - releaseCoeff);
    }

    void noteOff()
    {
        if (state != State::idle)
        {
            state = State::release;
            releaseCoeff = calcCoeff (releaseTime, kReleaseRatio);
            releaseBase = -kReleaseRatio * (1.0f - releaseCoeff);
        }
    }

    float getNextValue()
    {
        switch (state)
        {
            case State::idle:
                return 0.0f;

            case State::attack:
                if (attackTime <= 0.0f)
                {
                    output = 1.0f;
                    enterHold();
                    break;
                }
                output = attackBase + output * attackCoeff;
                if (output >= 1.0f)
                {
                    output = 1.0f;
                    enterHold();
                }
                break;

            case State::hold:
                if (++holdCounter >= holdSamples)
                    state = State::decay;
                break;

            case State::decay:
                output = decayBase + output * decayCoeff;
                if (output <= sustain + 0.0001f)
                {
                    output = sustain;
                    state = (sustain <= 0.0001f) ? State::idle : State::sustain;
                }
                break;

            case State::sustain:
                break;

            case State::release:
                output = releaseBase + output * releaseCoeff;
                if (output <= 0.0001f)
                {
                    output = 0.0f;
                    state = State::idle;
                }
                break;
        }
        return output;
    }

    bool isActive() const { return state != State::idle; }
    State getState() const { return state; }
    float getCurrentValue() const { return output; }

    void reset()
    {
        state = State::idle;
        output = 0.0f;
    }

    // Quick fade for choke groups (3-5ms linear ramp)
    void quickFade (int fadeSamples)
    {
        if (fadeSamples <= 0 || output <= 0.0f)
        {
            output = 0.0f;
            state = State::idle;
            return;
        }
        state = State::release;
        float fadeMs = 1000.0f * static_cast<float> (fadeSamples) / static_cast<float> (sampleRate);
        releaseCoeff = calcCoeff (fadeMs, kReleaseRatio);
        releaseBase = -kReleaseRatio * (1.0f - releaseCoeff);
    }

private:
    static constexpr float kAttackRatio = 0.3f;
    static constexpr float kDecayRatio = 0.0001f;
    static constexpr float kReleaseRatio = 0.0001f;

    void enterHold()
    {
        state = State::hold;
        holdCounter = 0;
    }

    float calcCoeff (float timeMs, float targetRatio) const
    {
        if (timeMs <= 0.0f) return 0.0f;
        float samples = static_cast<float> (sampleRate) * timeMs * 0.001f;
        return std::exp (-std::log ((1.0f + targetRatio) / targetRatio) / samples);
    }

    State state = State::idle;
    double sampleRate = 44100.0;
    float output = 0.0f;

    float attackTime = 0.5f;
    float holdTime = 10.0f;
    float decayTime = 200.0f;
    float sustain = 0.0f;
    float releaseTime = 100.0f;

    float attackCoeff = 0.0f, attackBase = 0.0f;
    float decayCoeff = 0.0f, decayBase = 0.0f;
    float releaseCoeff = 0.0f, releaseBase = 0.0f;
    int holdSamples = 0, holdCounter = 0;
};
