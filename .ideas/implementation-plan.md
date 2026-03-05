# Engine Drum Kit — Implementation Plan

## Phase Overview

The project has completed the Dream phase (specs written, scaffolding created).
This plan incorporates all findings from architecture research, audio-plugin-coder
integration analysis, JUCE 8 WebView best practices, drum DSP research, and
plugin best practices/anti-patterns research.

---

## Phase 1: Monorepo Integration

### 1.1 Move plugin into audio-plugin-coder
- Copy `plugins/EngineDrumKit/` into `audio-plugin-coder/plugins/EngineDrumKit/`
- Remove standalone `C:\EngineDrumKit\CMakeLists.txt` (root handles JUCE)
- Remove `libs/JUCE` reference (monorepo uses `_tools/JUCE`)

### 1.2 Create proper plugin CMakeLists.txt
- Follow CloudWash pattern (WebView plugin)
- `IS_SYNTH TRUE`, `NEEDS_MIDI_INPUT TRUE`, `AU_MAIN_TYPE kAudioUnitType_MusicDevice`
- `VST3_CATEGORIES "Instrument|Drum|Synth"`
- `juce_add_binary_data(EngineDrumKit_WebUI ...)` for web resources
- Platform-specific WebView flags (WebView2 static linking on Windows, NEEDS_WEB_BROWSER on Linux)
- Do NOT call `add_subdirectory()` for JUCE or `juce_add_modules()`
- Remove `COPY_PLUGIN_AFTER_BUILD` and `add_custom_command` file-copy

### 1.3 Restructure web resources
- Move `Resources/webview/index.html` → `Source/ui/public/index.html`
- Copy JUCE frontend library to `Source/ui/public/js/juce/index.js`
- Delete `Resources/` directory
- All web files listed in `juce_add_binary_data()`

### 1.4 Rewrite status.json
- Match APC template schema (version, complexity_score, phase_history, validation, framework_selection, error_recovery)
- Set `current_phase: "code"`, `ui_framework: "webview"`

---

## Phase 2: Complete APVTS Parameter Registration

### 2.1 Add missing per-pad parameters (x16)
- `pad{N}_fineTune` (Float, -100 to +100, default 0, cents)
- `pad{N}_midiNote` (Int, 0-127, default 36+N)
- `pad{N}_chokeGroup` (Int, 0-8, default 0)
- `pad{N}_filterType` (Choice: off/lp/hp/bp/notch, default lp)
- `pad{N}_filterEnvDecay` (Float, 1-3000, default 150, ms)
- `pad{N}_pitchEnvCurve` (Float, -1 to +1, default -0.5)
- `pad{N}_bitcrush` (Float, 0-1, default 0)
- `pad{N}_engineType` (Choice: piston/rotary/turbine/stirling, default piston)
- `pad{N}_strokeType` (Choice: intake/compression/power/exhaust, default power)

### 2.2 Add missing master parameters
- `master_compAttack` (Float, 0.1-100, default 5, ms)
- `master_compRelease` (Float, 10-1000, default 100, ms)
- `master_reverbDamp` (Float, 0-1, default 0.5)
- `master_delayTime` (Float, 0-2000, default 250, ms)
- `master_delayFeedback` (Float, 0-0.95, default 0.3)
- `master_delayMix` (Float, 0-1, default 0)
- `master_eqLow` (Float, -12 to +12, default 0, dB)
- `master_eqMid` (Float, -12 to +12, default 0, dB)
- `master_eqHigh` (Float, -12 to +12, default 0, dB)

### 2.3 Use NormalisableRange with skew
- Logarithmic skew for filterCutoff (20-20000 Hz)
- Logarithmic skew for decay/release times
- Use versioned ParameterID for future-proofing

### 2.4 Store parameter pointers
- Cache `getRawParameterValue()` pointers in constructor for audio-thread access
- Group by pad for efficient voice parameter updates

---

## Phase 3: Core DSP Implementation

### 3.1 Custom AHDSR Envelope
- State machine: Idle → Attack → Hold → Decay → Sustain → Release → Idle
- One-pole exponential segments (1 multiply-add per sample)
- Configurable curve via targetRatio
- Hold stage with sample counter at peak

### 3.2 Pitch Envelope
- One-pole exponential decay in semitones
- `pitchEnvCurve` maps to targetRatio (-1=snappy exponential, +1=linear)
- Convert to frequency ratio via `std::exp2(semitones / 12.0f)`

### 3.3 Filter Envelope
- Dedicated decay-only envelope (attack=0)
- Modulates SVF TPT cutoff in log domain: `baseCutoff * exp2(envValue * envAmount * 8.0f)`
- Per-sample `setCutoffFrequency()` is safe with TPT topology

### 3.4 Noise Generators
- WhiteNoise: xorshift32 PRNG
- PinkNoise: Paul Kellet 6-stage filter
- BrownNoise: one-pole LP on white noise

### 3.5 Implement createEngine() factory
- Switch on EngineType, return std::unique_ptr<SynthEngine>
- Pre-allocate engine pool for real-time-safe swapping

### 3.6 Wire DrumVoice envelopes and filter
- Connect AHDSR params from APVTS → voice
- Connect filter with SVF TPT + filter envelope
- Connect pitch envelope → engine frequency modulation
- Implement `quickFadeOut()` (3-5ms linear ramp for choke)

---

## Phase 4: Engine Implementations

### 4.1 PistonEngine (all 4 strokes)
- **Power (kick):** noise burst (1-5ms) → bandpass → waveshaper + sine with pitch sweep down
- **Exhaust (snare):** noise burst → comb filter (feedback + damping) → bandpass chain
- **Intake (hi-hat):** colored noise → resonant LP/BP + click transient
- **Compression (tom):** FM synthesis — carrier freq sweep, mod index envelope
- Engine-specific parameter labels (Bore, Stroke, Compression, RPM, Valve Timing, Cylinders)
- Cylinder count (ep5) controls internal voice stacking

### 4.2 RotaryEngine
- 3 overlapping phase-offset oscillators (one per rotor face)
- Each face: 4-phase micro-envelope
- Apex seal parameter (ep2) adds noise modulation
- Labels: Chamber Size, Eccentricity, Seal Tightness, Port Timing, Rotors, RPM

### 4.3 TurbineEngine
- Band-limited noise through steep BPF (blade-pass from ep0/Spool)
- Broadband noise through LP (combustion from ep2)
- Sine oscillator at blade-pass freq (whine from ep5)
- Independent envelopes per layer
- Labels: Spool, Stages, Combustion, Bypass, Nozzle, Whine

### 4.4 StirlingEngine
- Sine wave at mechanism frequency (ep4 selects alpha/beta/gamma)
- Amplitude modulated by temperature differential (ep0 - ep1)
- Regenerator (ep3) controls harmonic series rolloff
- Soft click transients from mechanical reversals
- Labels: Hot Temp, Cold Temp, Displacement, Regenerator, Mechanism, Pressure

### 4.5 Add processBlock() to SynthEngine
- `virtual void processBlock(float* output, int numSamples)` for inner-loop optimization
- Default implementation calls processSample() in a loop
- Engines override for tight, branch-free inner loops

---

## Phase 5: Voice Allocation & Per-Pad Buses

### 5.1 Override DrumSynthesiser::noteOn()
- Mono-per-pad: kill any voice on same pad (quickFadeOut)
- Choke groups: kill voices in same group (if group > 0)
- Oldest-voice-first stealing when pool exhausted
- Track voice age with incrementing counter

### 5.2 Implement voice → PadBus routing
- DrumVoice writes to `padBuses[padIndex].addSample()` instead of output buffer
- PadBus accumulates from multiple overlapping voices

### 5.3 PadBus processing chain
- Saturation (waveshaper — 2x oversample for aliasing)
- Bitcrusher (sample rate + bit depth reduction)
- Pan (equal-power cosine law) + Level (dB→gain with SmoothedValue)
- Send to reverb/delay buses
- Sum into master output

### 5.4 processBlock flow in PluginProcessor
1. Clear output + send buses
2. `synthesiser.renderNextBlock()` → voices write to PadBuses
3. For each pad: `padBuses[pad].processBlock(output, reverbSend, delaySend)`
4. `masterEffects.processBlock(output, reverbSend, delaySend)`

---

## Phase 6: Master Effects Chain

### 6.1 Compressor
- Already using juce::dsp::Compressor — wire all 4 params (thresh, ratio, attack, release)

### 6.2 3-Band EQ
- Low shelf, mid bell, high shelf using SVF TPT filters
- Fixed crossover frequencies (200 Hz, 3 kHz)
- +/-12 dB gain per band

### 6.3 Reverb
- Already using juce::dsp::Reverb — wire size, damp, mix
- Process reverb send bus → mix return into main output

### 6.4 Delay
- juce::dsp::DelayLine with fractional sample interpolation
- Time, feedback, mix parameters
- Process delay send bus → mix return into main output

### 6.5 Limiter
- Already using juce::dsp::Limiter — wire ceiling param
- Report zero latency (synthesizer, no input to compensate)

---

## Phase 7: WebView UI & C++ Bridge

### 7.1 Fix WebBrowserComponent setup
- `.withBackend(webview2)`
- `.withWinWebView2Options(userDataFolder, statusBarDisabled, bgColor)`
- `.withNativeIntegrationEnabled()` (CRITICAL — enables window.__JUCE__)
- `.withKeepPageLoadedWhenBrowserIsHidden()` (FL Studio fix)
- `.withResourceProvider(...)` serving from BinaryData

### 7.2 Register native functions
- `setParam(id, value)` — set APVTS parameter with beginChangeGesture/endChangeGesture
- `setEngineType(pad, type)` — swap engine on pad
- `getPresetList()` — return preset names
- `loadPreset(name)` / `savePreset(name)`

### 7.3 Register event listeners
- `knobDragStart(paramId)` → beginChangeGesture
- `knobDragEnd(paramId)` → endChangeGesture
- `knobChanged(paramId, value)` → setValueNotifyingHost

### 7.4 C++ → JS event emission
- Parameter changes: `emitEventIfBrowserIsVisible("paramChanged", {id, value})`
- Note-on events: `emitEventIfBrowserIsVisible("noteOn", {pad, velocity})`
- Metering: Timer at 30 Hz reading `std::atomic<float>` values
- Page-load guard: track `isPageReady` flag, never emit before `pageFinishedLoading()`

### 7.5 Batch parameter sync
- On page load, send all 495 parameters in a single batched event
- On preset load, batch all changes into one event

---

## Phase 8: WebView UI Implementation

### 8.1 Pad grid (4x4)
- Click to select, MIDI note display, engine type dot
- Note-on flash animation (100ms fade)
- JS pad generation already working — wire to native functions

### 8.2 Knob controls (SVG arc)
- 270-degree arc sweep, 2px stroke, CAD/blueprint style
- Vertical drag for value, shift+drag for fine control
- Double-click to reset default
- Right-click for exact value entry
- Wire to `knobDragStart`/`knobChanged`/`knobDragEnd` events

### 8.3 Dynamic engine parameter labels
- On engine type change, update ep0-ep5 labels from a JS label map
- Update section title: "ENGINE — PISTON" / "ENGINE — ROTARY" etc.

### 8.4 Master section
- Comp, EQ, reverb, delay, limiter knobs
- Output meter (driven by C++ timer → JS)
- Master level fader

---

## Phase 9: Three.js 3D Viewport

### 9.1 Setup
- Use UMD/IIFE build of Three.js (ES6 modules DON'T WORK in JUCE WebView)
- Include via `<script>` tag, bundled in BinaryData
- OrbitControls for camera rotation

### 9.2 Wireframe engine models
- LineSegments with LineBasicMaterial (no solid fills)
- Steel blue at 60% opacity, active parts at 100%
- Subtle bloom via EffectComposer + UnrealBloomPass

### 9.3 Per-engine models
- Piston: cylinders, pistons, crankshaft, con-rods
- Rotary: epitrochoid housing, triangular rotor, eccentric shaft
- Turbine: nacelle, blade discs, center shaft
- Stirling: cylinders, pistons, transfer tube, regenerator

### 9.4 Animation
- Note-on: geometry animates ~500ms matching amp envelope
- Stroke phase highlighting (brighter glow)
- Idle: slow ambient rotation (0.1 rad/s Y-axis)

---

## Phase 10: Preset System

### 10.1 State serialization
- Engine type + stroke type per pad stored in child ValueTree
- Version number in saved state for forward compatibility
- Handle missing params gracefully (new params get defaults)

### 10.2 Preset browser
- Expose preset list to WebView via native function
- Header dropdown with arrow key navigation
- Save/load/rename/delete presets

### 10.3 Factory presets
- Create 4-8 starter presets demonstrating each engine family
- Industrial kit, electronic kit, ambient kit, experimental kit

---

## Phase 11: Polish

### 11.1 Parameter smoothing
- SmoothedValue for level, pan, filter cutoff (5-20ms ramp)
- Linear smoothing for amplitude, multiplicative for frequency

### 11.2 Denormal prevention
- ScopedNoDenormals at top of processBlock (already present)
- 1e-18 DC offset in feedback paths (comb filter, reverb, delay)

### 11.3 Performance optimization
- FloatVectorOperations for buffer-level operations
- Polynomial sin() approximation in oscillators
- Branch-free inner loops in engines
- Profile at 32-sample buffer / 96 kHz

### 11.4 Plugin validation
- PluginVal level 5+ pass
- All 495 parameters roundtrip through state save/restore
- Test in Ableton, FL Studio, Reaper, Logic (AU), Cubase

### 11.5 Resize persistence
- Save editor dimensions in processor state
- Restore on editor creation
- setResizeLimits(800, 500, 1920, 1080)

---

## Constraints & Rules

### Audio Thread — NEVER:
- Allocate/free memory (new, delete, vector resize, string ops)
- Acquire locks (even try_lock — unlock() is a system call)
- Do I/O (files, logging, DBG, printf)
- Throw exceptions
- Use std::shared_ptr (atomic refcount non-deterministic)

### DAW Compatibility:
- Handle any calling order of prepareToPlay / setStateInformation
- Handle variable buffer sizes (1 to 8192+)
- Support all sample rates (44.1k to 192k)
- getTailLengthSeconds() must reflect actual reverb/delay tail
- Use beginChangeGesture/endChangeGesture for automation
- withKeepPageLoadedWhenBrowserIsHidden() for FL Studio

### WebView:
- ES6 modules silently fail — use UMD/IIFE builds or inline
- Never emit events before pageFinishedLoading()
- BinaryData resource provider, not file:// loading
- Member order: relays first, WebView second, attachments last
