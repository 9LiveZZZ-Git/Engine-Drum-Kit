#include "DrumVoice.h"
#include "DrumPadSound.h"
#include "PadBus.h"
#include <cmath>

DrumVoice::DrumVoice()
{
    filter.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
}

bool DrumVoice::canPlaySound (juce::SynthesiserSound* sound)
{
    if (auto* padSound = dynamic_cast<DrumPadSound*> (sound))
        return padSound->getPadIndex() == padIndex;
    return false;
}

void DrumVoice::startNote (int, float velocity, juce::SynthesiserSound*, int)
{
    noteVelocity = velocity;
    isFading = false;
    fadeGain = 1.0f;

    // Read current params and configure envelopes
    updateParametersFromAPVTS();

    // Prepare filter for current sample rate
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = getSampleRate();
    spec.maximumBlockSize = 512u;
    spec.numChannels = 1;
    filter.prepare (spec);

    // Trigger amp envelope
    ampEnv.trigger();

    // Trigger pitch envelope
    if (params != nullptr && params->pitchEnvAmt != nullptr)
    {
        pitchEnvOutput = params->pitchEnvAmt->load();
        float decayMs = params->pitchEnvDecay != nullptr ? params->pitchEnvDecay->load() : 30.0f;
        float curve = params->pitchEnvCurve != nullptr ? params->pitchEnvCurve->load() : -0.5f;
        // Curve adjusts decay speed: -1 = snappy (0.25x time), +1 = slow (4x time)
        float adjustedMs = decayMs * std::pow (4.0f, curve);
        float samples = static_cast<float> (getSampleRate()) * adjustedMs * 0.001f;
        pitchEnvCoeff = (samples > 0.0f) ? std::exp (-std::log (1000.0f) / samples) : 0.0f;
    }
    else
    {
        pitchEnvOutput = 0.0f;
        pitchEnvCoeff = 0.0f;
    }

    // Trigger filter envelope (decay from 1.0 to 0.0)
    filterEnvOutput = 1.0f;
    if (params != nullptr && params->filterEnvDecay != nullptr)
    {
        float filterDecayMs = params->filterEnvDecay->load();
        float samples = static_cast<float> (getSampleRate()) * filterDecayMs * 0.001f;
        filterEnvCoeff = (samples > 0.0f) ? std::exp (-std::log (1000.0f) / samples) : 0.0f;
    }
    else
    {
        filterEnvCoeff = 0.0f;
    }

    // Set tune on engine and trigger it
    if (activeEngine != nullptr)
    {
        if (params != nullptr)
        {
            float tune = params->tune != nullptr ? params->tune->load() : 0.0f;
            float fineTune = params->fineTune != nullptr ? params->fineTune->load() : 0.0f;
            activeEngine->setTuneSemitones (tune + fineTune * 0.01f);

            for (int e = 0; e < 6; ++e)
                if (params->ep[e] != nullptr)
                    activeEngine->setParameter (e, params->ep[e]->load());

            int strokeIdx = params->strokeType != nullptr
                          ? static_cast<int> (params->strokeType->load()) : 2;
            activeEngine->setStrokeType (static_cast<StrokeType> (strokeIdx));
        }

        activeEngine->noteOn (velocity);
    }
}

void DrumVoice::stopNote (float, bool allowTailOff)
{
    if (allowTailOff)
    {
        ampEnv.noteOff();
    }
    else
    {
        ampEnv.reset();
        if (activeEngine) activeEngine->noteOff();
        clearCurrentNote();
    }
}

void DrumVoice::renderNextBlock (juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    if (! isVoiceActive()) return;

    if (! ampEnv.isActive() || activeEngine == nullptr)
    {
        ampEnv.reset();
        clearCurrentNote();
        return;
    }

    if (! activeEngine->isActive())
    {
        ampEnv.reset();
        clearCurrentNote();
        return;
    }

    for (int i = startSample; i < startSample + numSamples; ++i)
    {
        // 1. Pitch envelope -> frequency ratio
        float pitchRatio = 1.0f;
        if (std::abs (pitchEnvOutput) > 0.001f)
        {
            pitchRatio = std::exp2 (pitchEnvOutput / 12.0f);
            pitchEnvOutput *= pitchEnvCoeff;
        }
        else
        {
            pitchEnvOutput = 0.0f;
        }
        activeEngine->setPitchRatio (pitchRatio);

        // 2. Engine produces raw sample
        float sample = activeEngine->processSample();

        // 3. Filter with envelope modulation
        if (filterEnabled)
        {
            float modulatedCutoff = filterBaseCutoff;
            if (filterEnvOutput > 0.001f)
            {
                modulatedCutoff = filterBaseCutoff * std::exp2 (filterEnvOutput * filterEnvAmount * 8.0f);
                filterEnvOutput *= filterEnvCoeff;
            }
            else
            {
                filterEnvOutput = 0.0f;
            }

            if (modulatedCutoff < 20.0f) modulatedCutoff = 20.0f;
            if (modulatedCutoff > 20000.0f) modulatedCutoff = 20000.0f;

            filter.setCutoffFrequency (modulatedCutoff);
            float filtered = filter.processSample (0, sample);
            sample = isNotchFilter ? (sample - filtered) : filtered;
        }

        // 4. Amp envelope
        float ampEnvVal = ampEnv.getNextValue();

        // 5. Choke fade
        if (isFading)
        {
            fadeGain -= fadeStep;
            if (fadeGain <= 0.0f)
            {
                fadeGain = 0.0f;
                ampEnv.reset();
                clearCurrentNote();
                return;
            }
            ampEnvVal *= fadeGain;
        }

        // 6. Apply amplitude (level/pan handled by PadBus)
        sample *= ampEnvVal * noteVelocity;

        // 7. Write to PadBus if available, otherwise direct to output
        if (padBus != nullptr)
        {
            padBus->addSample (i, sample);
        }
        else
        {
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.addSample (ch, i, sample);
        }
    }

    // Check if envelope finished
    if (! ampEnv.isActive())
    {
        if (activeEngine) activeEngine->noteOff();
        clearCurrentNote();
    }
}

void DrumVoice::setEngine (std::unique_ptr<SynthEngine> newEngine)
{
    engine = std::move (newEngine);
    activeEngine = engine.get();
}

void DrumVoice::initEnginePool()
{
    enginePool[static_cast<int> (EngineType::piston)]   = createEngine (EngineType::piston);
    enginePool[static_cast<int> (EngineType::rotary)]   = createEngine (EngineType::rotary);
    enginePool[static_cast<int> (EngineType::turbine)]  = createEngine (EngineType::turbine);
    enginePool[static_cast<int> (EngineType::stirling)] = createEngine (EngineType::stirling);
    activeEngine = enginePool[0].get();
}

void DrumVoice::selectEngine (EngineType type)
{
    int idx = static_cast<int> (type);
    if (idx >= 0 && idx < kNumEngineTypes && enginePool[idx] != nullptr)
        activeEngine = enginePool[idx].get();
}

void DrumVoice::prepareEngines (double sr, int blockSize)
{
    for (int i = 0; i < kNumEngineTypes; ++i)
        if (enginePool[i] != nullptr)
            enginePool[i]->prepare (sr, blockSize);

    // Also prepare the legacy engine if set via setEngine()
    if (engine != nullptr)
        engine->prepare (sr, blockSize);
}

void DrumVoice::quickFadeOut (int fadeSamples)
{
    if (! isVoiceActive()) return;

    if (fadeSamples <= 0)
    {
        ampEnv.reset();
        clearCurrentNote();
        return;
    }
    isFading = true;
    fadeGain = 1.0f;
    fadeStep = 1.0f / static_cast<float> (fadeSamples);
}

void DrumVoice::updateParametersFromAPVTS()
{
    if (params == nullptr) return;

    // Amp envelope
    float a = params->attack != nullptr ? params->attack->load() : 0.5f;
    float h = params->hold != nullptr ? params->hold->load() : 10.0f;
    float d = params->decay != nullptr ? params->decay->load() : 200.0f;
    float s = params->sustain != nullptr ? params->sustain->load() : 0.0f;
    float r = params->release != nullptr ? params->release->load() : 100.0f;
    ampEnv.setSampleRate (getSampleRate());
    ampEnv.setParameters (a, h, d, s, r);

    // Filter
    int fType = params->filterType != nullptr ? static_cast<int> (params->filterType->load()) : 0;
    updateFilterType (fType);
    filterBaseCutoff = params->filterCutoff != nullptr ? params->filterCutoff->load() : 8000.0f;
    float reso = params->filterReso != nullptr ? params->filterReso->load() : 0.2f;
    filterEnvAmount = params->filterEnvAmt != nullptr ? params->filterEnvAmt->load() : 0.3f;

    if (filterEnabled)
    {
        filter.setCutoffFrequency (filterBaseCutoff);
        // Map 0-1 resonance to Q factor: 0.707 (Butterworth) to 5.0
        float q = 0.707f + reso * 4.293f;
        filter.setResonance (q);
    }

}

void DrumVoice::updateFilterType (int type)
{
    currentFilterType = type;
    filterEnabled = (type != 0);
    isNotchFilter = (type == 4);

    if (filterEnabled)
    {
        switch (type)
        {
            case 1: filter.setType (juce::dsp::StateVariableTPTFilterType::lowpass); break;
            case 2: filter.setType (juce::dsp::StateVariableTPTFilterType::highpass); break;
            case 3: filter.setType (juce::dsp::StateVariableTPTFilterType::bandpass); break;
            case 4: filter.setType (juce::dsp::StateVariableTPTFilterType::bandpass); break; // notch = input - BP
            default: filter.setType (juce::dsp::StateVariableTPTFilterType::lowpass); break;
        }
    }
}
