#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include "SynthEngine.h"
#include "PadParams.h"

class PadBus;

class DrumSynthesiser : public juce::Synthesiser
{
public:
    static constexpr int NumPads = 16;
    static constexpr int VoicesPerPad = 2;

    DrumSynthesiser();

    void noteOn (int midiChannel, int midiNoteNumber, float velocity) override;

    void setEngineTypeForPad (int padIndex, EngineType type);
    EngineType getEngineTypeForPad (int padIndex) const;

    void setPadParams (int padIndex, const PadParams* p) { if (padIndex >= 0 && padIndex < NumPads) padParamPtrs[padIndex] = p; }
    void setPadBuses (PadBus* buses) { padBuses = buses; }

private:
    int findPadForNote (int midiNote) const;

    EngineType padEngineTypes[NumPads] = {};
    const PadParams* padParamPtrs[NumPads] = {};
    PadBus* padBuses = nullptr;
    uint64_t voiceAgeCounter = 0;
};
