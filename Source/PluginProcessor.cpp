#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "DSP/DrumVoice.h"

EngineDrumKitProcessor::EngineDrumKitProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout()),
      presetManager (apvts)
{
    // Cache raw parameter pointers for audio-thread access
    for (int p = 0; p < DrumSynthesiser::NumPads; ++p)
    {
        auto prefix = "pad" + juce::String (p) + "_";

        padParams[p].engineType    = apvts.getRawParameterValue (prefix + "engineType");
        padParams[p].strokeType    = apvts.getRawParameterValue (prefix + "strokeType");
        padParams[p].tune          = apvts.getRawParameterValue (prefix + "tune");
        padParams[p].fineTune      = apvts.getRawParameterValue (prefix + "fineTune");
        padParams[p].level         = apvts.getRawParameterValue (prefix + "level");
        padParams[p].pan           = apvts.getRawParameterValue (prefix + "pan");
        padParams[p].midiNote      = apvts.getRawParameterValue (prefix + "midiNote");
        padParams[p].chokeGroup    = apvts.getRawParameterValue (prefix + "chokeGroup");

        padParams[p].attack        = apvts.getRawParameterValue (prefix + "attack");
        padParams[p].hold          = apvts.getRawParameterValue (prefix + "hold");
        padParams[p].decay         = apvts.getRawParameterValue (prefix + "decay");
        padParams[p].sustain       = apvts.getRawParameterValue (prefix + "sustain");
        padParams[p].release       = apvts.getRawParameterValue (prefix + "release");

        padParams[p].filterType    = apvts.getRawParameterValue (prefix + "filterType");
        padParams[p].filterCutoff  = apvts.getRawParameterValue (prefix + "filterCutoff");
        padParams[p].filterReso    = apvts.getRawParameterValue (prefix + "filterReso");
        padParams[p].filterEnvAmt  = apvts.getRawParameterValue (prefix + "filterEnvAmt");
        padParams[p].filterEnvDecay = apvts.getRawParameterValue (prefix + "filterEnvDecay");

        padParams[p].pitchEnvAmt   = apvts.getRawParameterValue (prefix + "pitchEnvAmt");
        padParams[p].pitchEnvDecay = apvts.getRawParameterValue (prefix + "pitchEnvDecay");
        padParams[p].pitchEnvCurve = apvts.getRawParameterValue (prefix + "pitchEnvCurve");

        for (int e = 0; e < 6; ++e)
            padParams[p].ep[e] = apvts.getRawParameterValue (prefix + "ep" + juce::String (e));

        padParams[p].saturation    = apvts.getRawParameterValue (prefix + "saturation");
        padParams[p].bitcrush      = apvts.getRawParameterValue (prefix + "bitcrush");
        padParams[p].reverbSend    = apvts.getRawParameterValue (prefix + "reverbSend");
        padParams[p].delaySend     = apvts.getRawParameterValue (prefix + "delaySend");

        // Wire pad params to synthesiser
        synthesiser.setPadParams (p, &padParams[p]);
    }

    // Cache master parameter pointers
    masterLevel          = apvts.getRawParameterValue ("master_level");
    masterCompThresh     = apvts.getRawParameterValue ("master_compThresh");
    masterCompRatio      = apvts.getRawParameterValue ("master_compRatio");
    masterCompAttack     = apvts.getRawParameterValue ("master_compAttack");
    masterCompRelease    = apvts.getRawParameterValue ("master_compRelease");
    masterReverbSize     = apvts.getRawParameterValue ("master_reverbSize");
    masterReverbDamp     = apvts.getRawParameterValue ("master_reverbDamp");
    masterReverbMix      = apvts.getRawParameterValue ("master_reverbMix");
    masterDelayTime      = apvts.getRawParameterValue ("master_delayTime");
    masterDelayFeedback  = apvts.getRawParameterValue ("master_delayFeedback");
    masterDelayMix       = apvts.getRawParameterValue ("master_delayMix");
    masterLimiterCeiling = apvts.getRawParameterValue ("master_limiterCeiling");
    masterEqLow          = apvts.getRawParameterValue ("master_eqLow");
    masterEqMid          = apvts.getRawParameterValue ("master_eqMid");
    masterEqHigh         = apvts.getRawParameterValue ("master_eqHigh");

    // Wire PadBuses to synthesiser
    synthesiser.setPadBuses (padBuses);

    // Wire parameter pointers, PadBuses, and pre-allocate engine pools
    for (int v = 0; v < synthesiser.getNumVoices(); ++v)
    {
        if (auto* voice = dynamic_cast<DrumVoice*> (synthesiser.getVoice (v)))
        {
            int pad = voice->getPadIndex();
            voice->setParams (&padParams[pad]);
            voice->setPadBus (&padBuses[pad]);
            voice->initEnginePool();
        }
    }
}

EngineDrumKitProcessor::~EngineDrumKitProcessor() {}

juce::AudioProcessorValueTreeState::ParameterLayout EngineDrumKitProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto freqRange = juce::NormalisableRange<float> (20.0f, 20000.0f, 0.1f,
        std::log (0.5f) / std::log ((1000.0f - 20.0f) / (20000.0f - 20.0f)));

    // Per-pad parameters (16 pads x 31 params = 496)
    for (int p = 0; p < DrumSynthesiser::NumPads; ++p)
    {
        auto prefix = "pad" + juce::String (p) + "_";
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> (
            "pad" + juce::String (p), "Pad " + juce::String (p + 1), "|");

        // Core Voice
        group->addChild (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { prefix + "engineType", 1 }, "Engine Type",
            juce::StringArray { "Piston", "Rotary", "Turbine", "Stirling" }, 0));

        group->addChild (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { prefix + "strokeType", 1 }, "Stroke Phase",
            juce::StringArray { "Intake", "Compression", "Power", "Exhaust" }, 2));

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { prefix + "tune", 1 }, "Tune",
            juce::NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f));

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { prefix + "fineTune", 1 }, "Fine Tune",
            juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f));

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { prefix + "level", 1 }, "Level",
            juce::NormalisableRange<float> (-60.0f, 6.0f, 0.1f), -6.0f));

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { prefix + "pan", 1 }, "Pan",
            juce::NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f));

        group->addChild (std::make_unique<juce::AudioParameterInt> (
            juce::ParameterID { prefix + "midiNote", 1 }, "MIDI Note",
            0, 127, 36 + p));

        group->addChild (std::make_unique<juce::AudioParameterInt> (
            juce::ParameterID { prefix + "chokeGroup", 1 }, "Choke Group",
            0, 8, 0));

        // Amplitude Envelope
        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { prefix + "attack", 1 }, "Attack",
            juce::NormalisableRange<float> (0.0f, 500.0f, 0.1f, 0.4f), 0.5f));

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { prefix + "hold", 1 }, "Hold",
            juce::NormalisableRange<float> (0.0f, 2000.0f, 0.1f, 0.4f), 10.0f));

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { prefix + "decay", 1 }, "Decay",
            juce::NormalisableRange<float> (1.0f, 5000.0f, 0.1f, 0.35f), 200.0f));

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { prefix + "sustain", 1 }, "Sustain",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.0f));

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { prefix + "release", 1 }, "Release",
            juce::NormalisableRange<float> (1.0f, 5000.0f, 0.1f, 0.35f), 100.0f));

        // Filter
        group->addChild (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { prefix + "filterType", 1 }, "Filter Type",
            juce::StringArray { "Off", "LP", "HP", "BP", "Notch" }, 1));

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { prefix + "filterCutoff", 1 }, "Cutoff",
            freqRange, 8000.0f));

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { prefix + "filterReso", 1 }, "Resonance",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.2f));

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { prefix + "filterEnvAmt", 1 }, "Filt Env",
            juce::NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.3f));

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { prefix + "filterEnvDecay", 1 }, "Filt Decay",
            juce::NormalisableRange<float> (1.0f, 3000.0f, 0.1f, 0.35f), 150.0f));

        // Pitch Envelope
        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { prefix + "pitchEnvAmt", 1 }, "Pitch Amt",
            juce::NormalisableRange<float> (-48.0f, 48.0f, 0.01f), 12.0f));

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { prefix + "pitchEnvDecay", 1 }, "Pitch Dec",
            juce::NormalisableRange<float> (1.0f, 1000.0f, 0.1f, 0.35f), 30.0f));

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { prefix + "pitchEnvCurve", 1 }, "Pitch Curve",
            juce::NormalisableRange<float> (-1.0f, 1.0f, 0.01f), -0.5f));

        // Engine-Specific Slots
        for (int e = 0; e < 6; ++e)
            group->addChild (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { prefix + "ep" + juce::String (e), 1 },
                "EP" + juce::String (e),
                juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f));

        // Per-Pad Effects
        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { prefix + "saturation", 1 }, "Saturation",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.0f));

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { prefix + "bitcrush", 1 }, "Bit Crush",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.0f));

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { prefix + "reverbSend", 1 }, "Reverb Send",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.15f));

        group->addChild (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { prefix + "delaySend", 1 }, "Delay Send",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.0f));

        layout.add (std::move (group));
    }

    // Master parameters (15)
    auto master = std::make_unique<juce::AudioProcessorParameterGroup> ("master", "Master", "|");

    master->addChild (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "master_level", 1 }, "Master Level",
        juce::NormalisableRange<float> (-60.0f, 6.0f, 0.1f), 0.0f));

    master->addChild (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "master_compThresh", 1 }, "Comp Threshold",
        juce::NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -12.0f));

    master->addChild (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "master_compRatio", 1 }, "Comp Ratio",
        juce::NormalisableRange<float> (1.0f, 20.0f, 0.1f, 0.5f), 4.0f));

    master->addChild (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "master_compAttack", 1 }, "Comp Attack",
        juce::NormalisableRange<float> (0.1f, 100.0f, 0.1f, 0.4f), 5.0f));

    master->addChild (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "master_compRelease", 1 }, "Comp Release",
        juce::NormalisableRange<float> (10.0f, 1000.0f, 0.1f, 0.35f), 100.0f));

    master->addChild (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "master_reverbSize", 1 }, "Reverb Size",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.3f));

    master->addChild (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "master_reverbDamp", 1 }, "Reverb Damp",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f));

    master->addChild (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "master_reverbMix", 1 }, "Reverb Mix",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.15f));

    master->addChild (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "master_delayTime", 1 }, "Delay Time",
        juce::NormalisableRange<float> (0.0f, 2000.0f, 0.1f, 0.4f), 250.0f));

    master->addChild (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "master_delayFeedback", 1 }, "Delay Feedback",
        juce::NormalisableRange<float> (0.0f, 0.95f, 0.01f), 0.3f));

    master->addChild (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "master_delayMix", 1 }, "Delay Mix",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.0f));

    master->addChild (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "master_limiterCeiling", 1 }, "Limiter Ceiling",
        juce::NormalisableRange<float> (-6.0f, 0.0f, 0.01f), -0.3f));

    master->addChild (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "master_eqLow", 1 }, "EQ Low",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));

    master->addChild (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "master_eqMid", 1 }, "EQ Mid",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));

    master->addChild (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "master_eqHigh", 1 }, "EQ High",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));

    layout.add (std::move (master));

    return layout;
}

void EngineDrumKitProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    synthesiser.setCurrentPlaybackSampleRate (sampleRate);

    // Prepare all engine pools for all voices
    for (int v = 0; v < synthesiser.getNumVoices(); ++v)
    {
        if (auto* voice = dynamic_cast<DrumVoice*> (synthesiser.getVoice (v)))
            voice->prepareEngines (sampleRate, samplesPerBlock);
    }

    // Prepare PadBuses
    for (auto& bus : padBuses)
        bus.prepare (sampleRate, samplesPerBlock);

    // Prepare send buses
    reverbSendBus.setSize (2, samplesPerBlock);
    delaySendBus.setSize (2, samplesPerBlock);

    masterEffects.prepare (sampleRate, samplesPerBlock);
}

void EngineDrumKitProcessor::releaseResources() {}

void EngineDrumKitProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    int numSamples = buffer.getNumSamples();

    // 1. Clear output and send buses
    buffer.clear();
    reverbSendBus.clear();
    delaySendBus.clear();

    // Clear all PadBus internal buffers
    for (auto& bus : padBuses)
        bus.clearBuffer (numSamples);

    // 2. Update per-pad bus parameters from APVTS
    for (int p = 0; p < DrumSynthesiser::NumPads; ++p)
    {
        if (padParams[p].saturation != nullptr)
            padBuses[p].setSaturation (padParams[p].saturation->load());
        if (padParams[p].bitcrush != nullptr)
            padBuses[p].setBitcrush (padParams[p].bitcrush->load());
        if (padParams[p].level != nullptr)
            padBuses[p].setLevel (padParams[p].level->load());
        if (padParams[p].pan != nullptr)
            padBuses[p].setPan (padParams[p].pan->load());
        if (padParams[p].reverbSend != nullptr)
            padBuses[p].setReverbSend (padParams[p].reverbSend->load());
        if (padParams[p].delaySend != nullptr)
            padBuses[p].setDelaySend (padParams[p].delaySend->load());
    }

    // 3. Update master effects parameters from APVTS
    masterEffects.setCompressor (
        masterCompThresh->load(), masterCompRatio->load(),
        masterCompAttack->load(), masterCompRelease->load());
    masterEffects.setReverb (
        masterReverbSize->load(), masterReverbDamp->load(), masterReverbMix->load());
    masterEffects.setDelay (
        masterDelayTime->load(), masterDelayFeedback->load(), masterDelayMix->load());
    masterEffects.setEQ (masterEqLow->load(), masterEqMid->load(), masterEqHigh->load());
    masterEffects.setLimiter (masterLimiterCeiling->load());
    masterEffects.setMasterLevel (masterLevel->load());

    // 4. Render synthesiser — voices write to PadBuses via addSample()
    synthesiser.renderNextBlock (buffer, midi, 0, numSamples);

    // 5. Process each PadBus and sum into output + send buses
    // Note: buffer was used as the renderNextBlock target but voices write to PadBuses,
    // so buffer should still be clear. Re-clear just in case of any fallback direct writes.
    buffer.clear();

    for (int p = 0; p < DrumSynthesiser::NumPads; ++p)
        padBuses[p].processBlock (buffer, &reverbSendBus, &delaySendBus, numSamples);

    // 6. Master chain: comp → EQ → reverb return → delay return → limiter → gain
    masterEffects.process (buffer, reverbSendBus, delaySendBus);
}

juce::AudioProcessorEditor* EngineDrumKitProcessor::createEditor()
{
    return new EngineDrumKitEditor (*this);
}

void EngineDrumKitProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void EngineDrumKitProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EngineDrumKitProcessor();
}
