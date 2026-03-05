#include "DrumSynthesiser.h"
#include "DrumVoice.h"
#include "DrumPadSound.h"
#include "PadBus.h"

DrumSynthesiser::DrumSynthesiser()
{
    for (int p = 0; p < NumPads; ++p)
    {
        padEngineTypes[p] = EngineType::piston;
        addSound (new DrumPadSound (p, 36 + p, EngineType::piston));
    }

    for (int v = 0; v < NumPads * VoicesPerPad; ++v)
    {
        auto* voice = new DrumVoice();
        voice->setPadIndex (v / VoicesPerPad);
        addVoice (voice);
    }
}

void DrumSynthesiser::noteOn (int /*midiChannel*/, int midiNoteNumber, float velocity)
{
    // Find which pad this note belongs to
    int padIndex = findPadForNote (midiNoteNumber);
    if (padIndex < 0) return;

    // Read choke group from APVTS params
    int chokeGroup = 0;
    if (padParamPtrs[padIndex] != nullptr && padParamPtrs[padIndex]->chokeGroup != nullptr)
        chokeGroup = static_cast<int> (padParamPtrs[padIndex]->chokeGroup->load());

    // Read engine type from APVTS and swap if changed
    if (padParamPtrs[padIndex] != nullptr && padParamPtrs[padIndex]->engineType != nullptr)
    {
        auto newType = static_cast<EngineType> (static_cast<int> (padParamPtrs[padIndex]->engineType->load()));
        if (newType != padEngineTypes[padIndex])
            setEngineTypeForPad (padIndex, newType);
    }

    // Choke: kill existing voices on same pad (mono-per-pad)
    // and voices in same choke group (if group > 0)
    constexpr int kChokeFadeSamples = 128; // ~3ms at 44.1kHz
    for (int v = 0; v < getNumVoices(); ++v)
    {
        if (auto* dv = dynamic_cast<DrumVoice*> (getVoice (v)))
        {
            if (! dv->isVoiceActive()) continue;

            bool shouldChoke = false;

            // Mono-per-pad: kill voices on the same pad
            if (dv->getPadIndex() == padIndex)
                shouldChoke = true;

            // Choke group: kill voices in the same group (group > 0)
            if (chokeGroup > 0 && dv->getChokeGroup() == chokeGroup)
                shouldChoke = true;

            if (shouldChoke)
                dv->quickFadeOut (kChokeFadeSamples);
        }
    }

    // Find a free voice for this pad
    DrumVoice* bestVoice = nullptr;
    uint64_t oldestAge = UINT64_MAX;

    // First pass: find an inactive voice assigned to this pad
    for (int v = 0; v < getNumVoices(); ++v)
    {
        if (auto* dv = dynamic_cast<DrumVoice*> (getVoice (v)))
        {
            if (dv->getPadIndex() == padIndex && ! dv->isVoiceActive())
            {
                bestVoice = dv;
                break;
            }
        }
    }

    // Second pass: find any inactive voice
    if (bestVoice == nullptr)
    {
        for (int v = 0; v < getNumVoices(); ++v)
        {
            if (auto* dv = dynamic_cast<DrumVoice*> (getVoice (v)))
            {
                if (! dv->isVoiceActive())
                {
                    bestVoice = dv;
                    break;
                }
            }
        }
    }

    // Third pass: steal oldest voice
    if (bestVoice == nullptr)
    {
        for (int v = 0; v < getNumVoices(); ++v)
        {
            if (auto* dv = dynamic_cast<DrumVoice*> (getVoice (v)))
            {
                if (dv->getVoiceAge() < oldestAge)
                {
                    oldestAge = dv->getVoiceAge();
                    bestVoice = dv;
                }
            }
        }
        // Note: don't call quickFadeOut here — startNote() immediately resets
        // isFading, so the fade would never execute. The voice is simply
        // repurposed. For drums under extreme polyphony this is acceptable.
    }

    if (bestVoice == nullptr) return;

    // Configure voice for this pad
    bestVoice->setPadIndex (padIndex);
    bestVoice->setChokeGroup (chokeGroup);
    bestVoice->setVoiceAge (++voiceAgeCounter);
    bestVoice->setParams (padParamPtrs[padIndex]);

    // Set up PadBus routing
    if (padBuses != nullptr)
        bestVoice->setPadBus (&padBuses[padIndex]);

    // Select engine type (RT-safe — no allocation, just pointer switch)
    bestVoice->selectEngine (padEngineTypes[padIndex]);

    // Find the matching sound
    for (int s = 0; s < getNumSounds(); ++s)
    {
        if (auto* padSound = dynamic_cast<DrumPadSound*> (getSound (s).get()))
        {
            if (padSound->getPadIndex() == padIndex)
            {
                bestVoice->startNote (midiNoteNumber, velocity, padSound, 0);
                return;
            }
        }
    }
}

void DrumSynthesiser::setEngineTypeForPad (int padIndex, EngineType type)
{
    if (padIndex < 0 || padIndex >= NumPads) return;
    padEngineTypes[padIndex] = type;
    if (auto* sound = dynamic_cast<DrumPadSound*> (getSound (padIndex).get()))
        sound->setEngineType (type);
}

EngineType DrumSynthesiser::getEngineTypeForPad (int padIndex) const
{
    if (padIndex < 0 || padIndex >= NumPads) return EngineType::piston;
    return padEngineTypes[padIndex];
}

int DrumSynthesiser::findPadForNote (int midiNote) const
{
    // Check APVTS midi note assignments
    for (int p = 0; p < NumPads; ++p)
    {
        if (padParamPtrs[p] != nullptr && padParamPtrs[p]->midiNote != nullptr)
        {
            if (static_cast<int> (padParamPtrs[p]->midiNote->load()) == midiNote)
                return p;
        }
    }

    // Fallback: check DrumPadSound assignments
    for (int s = 0; s < getNumSounds(); ++s)
    {
        if (auto* padSound = dynamic_cast<DrumPadSound*> (getSound (s).get()))
        {
            if (padSound->getMidiNote() == midiNote)
                return padSound->getPadIndex();
        }
    }

    return -1;
}
