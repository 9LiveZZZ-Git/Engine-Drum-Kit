#pragma once
#include <atomic>

// Raw parameter pointers cached from APVTS for real-time audio thread access.
// Each pointer is obtained via getRawParameterValue() in the processor constructor.
// Voices read these atomics directly — no string lookups on audio thread.

struct PadParams
{
    // Core voice
    std::atomic<float>* engineType = nullptr;
    std::atomic<float>* strokeType = nullptr;
    std::atomic<float>* tune = nullptr;
    std::atomic<float>* fineTune = nullptr;
    std::atomic<float>* level = nullptr;
    std::atomic<float>* pan = nullptr;
    std::atomic<float>* midiNote = nullptr;
    std::atomic<float>* chokeGroup = nullptr;

    // Amp envelope (AHDSR)
    std::atomic<float>* attack = nullptr;
    std::atomic<float>* hold = nullptr;
    std::atomic<float>* decay = nullptr;
    std::atomic<float>* sustain = nullptr;
    std::atomic<float>* release = nullptr;

    // Filter
    std::atomic<float>* filterType = nullptr;
    std::atomic<float>* filterCutoff = nullptr;
    std::atomic<float>* filterReso = nullptr;
    std::atomic<float>* filterEnvAmt = nullptr;
    std::atomic<float>* filterEnvDecay = nullptr;

    // Pitch envelope
    std::atomic<float>* pitchEnvAmt = nullptr;
    std::atomic<float>* pitchEnvDecay = nullptr;
    std::atomic<float>* pitchEnvCurve = nullptr;

    // Engine-specific slots (ep0-ep5)
    std::atomic<float>* ep[6] = {};

    // Per-pad effects
    std::atomic<float>* saturation = nullptr;
    std::atomic<float>* bitcrush = nullptr;
    std::atomic<float>* reverbSend = nullptr;
    std::atomic<float>* delaySend = nullptr;
};
