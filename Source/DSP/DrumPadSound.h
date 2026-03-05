#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include "SynthEngine.h"

class DrumPadSound : public juce::SynthesiserSound
{
public:
    DrumPadSound (int padIdx, int midiNote, EngineType engineType)
        : padIndex (padIdx), note (midiNote), type (engineType) {}

    bool appliesToNote (int midiNoteNumber) override { return midiNoteNumber == note; }
    bool appliesToChannel (int) override { return true; }

    int getPadIndex() const { return padIndex; }
    int getMidiNote() const { return note; }
    EngineType getEngineType() const { return type; }
    void setEngineType (EngineType t) { type = t; }
    void setMidiNote (int n) { note = n; }

private:
    int padIndex;
    int note;
    EngineType type;
};
