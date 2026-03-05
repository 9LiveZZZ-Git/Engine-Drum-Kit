# Engine Drum Kit — Architecture Specification

## UI Framework

**WebView** (HTML5/CSS/JS via JUCE 8 WebBrowserComponent).
Rationale: Three.js for 3D engine visualization, CSS for blueprint grid overlays, rapid iteration.

## Class Hierarchy

```
PluginProcessor : juce::AudioProcessor
├── juce::AudioProcessorValueTreeState  (parameter storage)
├── DrumSynthesiser : juce::Synthesiser
│   ├── DrumVoice[0..31] : juce::SynthesiserVoice
│   │   ├── std::unique_ptr<SynthEngine>     (swappable via factory)
│   │   ├── PitchEnvelope
│   │   ├── AmpEnvelope (AHDSR)
│   │   ├── FilterEnvelope
│   │   └── juce::dsp::StateVariableTPTFilter
│   └── DrumPadSound[0..15] : juce::SynthesiserSound
│       └── int midiNote, EngineType type
├── PadBus[0..15]                 (per-pad effect bus, runs continuously)
│   ├── juce::dsp::WaveShaper     (saturation)
│   ├── Bitcrusher                (custom)
│   └── Send levels (reverb, delay)
├── MasterEffectsChain
│   ├── juce::dsp::Compressor
│   ├── 3-band EQ (low/mid/high shelves)
│   ├── juce::dsp::Reverb
│   ├── DelayLine
│   └── juce::dsp::Limiter
└── PluginEditor : juce::AudioProcessorEditor
    └── juce::WebBrowserComponent  (hosts Resources/webview/index.html)
```

## SynthEngine Base Class

```cpp
class SynthEngine {
public:
    virtual ~SynthEngine() = default;
    virtual void prepare(double sampleRate, int samplesPerBlock) = 0;
    virtual void noteOn(float velocity) = 0;
    virtual void noteOff() = 0;
    virtual float processSample() = 0;  // returns mono sample
    virtual void setParameter(int slot, float value) = 0;  // ep0–ep5
    virtual juce::String getParameterLabel(int slot) const = 0;
    virtual bool isActive() const = 0;
};
```

## Concrete Engine Implementations

### PistonEngine : SynthEngine
**Power stroke** (kick): noise burst (1–5ms) → bandpass → waveshaper + sine osc w/ pitch sweep down.
**Exhaust stroke** (snare): noise burst → comb filter (pipe resonance, delay = pipe length) → bandpass chain.
**Intake stroke** (hi-hat): colored noise → resonant LP/BP (cutoff = port freq, Q = manifold reso) + click transient.
**Compression stroke** (tom): FM synthesis — carrier freq sweeps up, mod index increases over envelope.

Cylinder count (ep5) controls internal voice stacking with firing-order phase offsets.
RPM (ep3) modulates envelope times and pitch sweep rates.

### RotaryEngine : SynthEngine
Near-continuous tone generation using 3 overlapping phase-offset oscillators (one per rotor face).
Each face runs through its own 4-phase micro-envelope.
Result: smooth, tonal percussion with buzzy character.
Apex seal parameter (ep2) adds noise modulation.

### TurbineEngine : SynthEngine
Layered noise generators:
- Band-limited noise through steep bandpass (blade-pass frequency from ep0/Spool)
- Broadband noise through LP (combustion from ep2)
- Sine oscillator at blade-pass freq (whine from ep5)
All summed with independent envelopes. No discrete attack transient — continuous texture.

### StirlingEngine : SynthEngine
Gentle displacement-based synthesis:
- Sine wave at mechanism frequency (ep4 selects alpha/beta/gamma topology)
- Amplitude modulated by temperature differential (ep0 - ep1)
- Regenerator parameter (ep3) controls harmonic series rolloff
- Soft click transients from mechanical valve/piston reversals

## Signal Flow

```
MIDI Note On
    │
    ▼
DrumSynthesiser.noteOn(channel, note, velocity)
    │
    ├─ findFreeVoice() — choke group kills previous voice on same pad
    │
    ▼
DrumVoice.startNote()
    │
    ├─ SynthEngine.noteOn(velocity)
    ├─ AmpEnvelope.trigger()
    ├─ PitchEnvelope.trigger()
    └─ FilterEnvelope.trigger()
    
Per-sample rendering:
    │
    SynthEngine.processSample()
    × PitchEnvelope.getNextValue()   → applied inside engine
    → Filter(sample, FilterEnvelope) → filtered
    × AmpEnvelope.getNextValue()     → amplitude shaped
    → write to PadBus[padIndex]
    
PadBus (per-pad, continuous):
    │
    → Saturation (waveshaper)
    → Bitcrusher
    → Pan + Level → stereo
    → Send to reverb/delay buses
    → Sum into master bus
    
Master bus:
    │
    → Compressor
    → 3-band EQ
    → Reverb return mixed in
    → Delay return mixed in
    → Limiter
    → Output
```

## WebView ↔ C++ Communication

Use `juce::WebBrowserComponent::Options::withNativeFunction()` to register C++ callbacks:

```cpp
// C++ → JS: push parameter updates
webView.emitEventIfBrowserIsVisible("paramChanged", paramId, value);

// JS → C++: user changed knob in UI
options.withNativeFunction("setParam", [this](auto& args) {
    auto id = args[0].toString();
    auto val = args[1].toDouble();
    apvts.getParameter(id)->setValueNotifyingHost(val);
});

// JS → C++: user selected engine type for pad N
options.withNativeFunction("setEngineType", [this](auto& args) {
    int pad = args[0].toInt();
    auto type = args[1].toString();
    synthesiser.setEngineTypeForPad(pad, type);
});
```

The WebView loads `Resources/webview/index.html` which contains the full Three.js visualization and CAD-style control surface.

## State Persistence

- APVTS handles all automatable parameters automatically via getStateInformation/setStateInformation
- Engine type selections stored as child ValueTree: `<EngineTypes pad0="piston" pad1="rotary" .../>`
- Presets: XML files in user app data directory, managed by a PresetManager class
- Preset list exposed to WebView via native function

## Voice Allocation

- Max 32 voices (2 per pad for overlap during retrigger)
- Choke groups: voices in same choke group kill each other on noteOn
- Voice stealing: oldest voice first when pool exhausted
- Mono-per-pad mode: retrigger always kills previous voice on that pad (default)

## Build Configuration

- JUCE 8 as git submodule
- CMake 3.22+
- C++20
- Targets: VST3, Standalone, AU (macOS)
- WebView2 bundled for Windows (Edge runtime)
