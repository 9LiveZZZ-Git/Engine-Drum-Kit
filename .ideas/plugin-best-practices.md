# VST3/AU Plugin Development Best Practices, Anti-Patterns, and Constraints (2025-2026)

Comprehensive reference compiled from JUCE forum discussions, ADC talks, KVR developer
discussions, Steinberg/Apple documentation, and expert blog posts.

---

## Table of Contents

1. [Audio Thread Rules (CRITICAL)](#1-audio-thread-rules-critical)
2. [Plugin Hosting Compatibility](#2-plugin-hosting-compatibility)
3. [Parameter Best Practices](#3-parameter-best-practices)
4. [Memory and Performance](#4-memory-and-performance)
5. [State Persistence](#5-state-persistence)
6. [UI Thread Safety](#6-ui-thread-safety)
7. [VST3/AU Format-Specific Constraints](#7-vst3au-format-specific-constraints)
8. [Common Anti-Patterns / "What NOT to Do"](#8-common-anti-patterns--what-not-to-do)
9. [Distribution and Deployment](#9-distribution-and-deployment)

---

## 1. Audio Thread Rules (CRITICAL)

### The Cardinal Rule

> "If you don't know how long it will take, don't do it."
> -- Ross Bencina, "Real-time audio programming 101: time waits for nothing"

The audio callback (`processBlock`) must complete within the time window defined by the
buffer size (typically 128-512 samples) at the current sample rate. At 44.1 kHz with a
128-sample buffer, you have approximately **2.9 milliseconds** to process all audio. Any
operation that takes unpredictable time will cause audible artifacts.

### What You Must NEVER Do on the Audio Thread

**Memory Allocation / Deallocation:**
- NEVER call `new`, `delete`, `malloc`, `free`, or any container method that allocates
  (e.g., `std::vector::push_back` that triggers reallocation, `std::string` construction)
- NEVER use `std::shared_ptr` -- its atomic reference counting introduces non-deterministic
  contention, and its destructor may run at unpredictable times causing audio dropouts
- NEVER create or destroy JUCE objects that allocate internally

**Locks and Blocking:**
- NEVER acquire a mutex, semaphore, or any blocking synchronization primitive
- NEVER use `std::mutex::lock()` -- if another thread holds the lock, the audio thread
  blocks indefinitely
- NEVER use `std::mutex::try_lock()` either -- while it returns immediately, the
  `std::unique_lock` destructor calls `unlock()`, which may trigger OS scheduler
  interaction to wake waiting threads (a system call that violates real-time safety)
- NEVER wait on a condition variable, future, or promise
- NEVER call `Thread::sleep()` or any waiting function

**System Calls and I/O:**
- NEVER read or write files
- NEVER call `printf`, `NSLog`, `DBG`, `std::cout`, or any logging function
- NEVER make network requests
- NEVER call GUI/windowing APIs
- NEVER call any OS function whose timing is unpredictable

**Other Forbidden Operations:**
- NEVER throw or catch exceptions (unwinding is unpredictable)
- NEVER use virtual function calls in tight inner loops (vtable lookup can cause cache
  misses; fine at voice-level dispatch, not per-sample)
- NEVER branch unpredictably in DSP inner loops where avoidable
- NEVER launch threads from the audio callback
- NEVER call `MessageManager::callAsync()` -- it contains potential locks internally

### What Happens When You Violate These Rules

**Priority Inversion:** When the audio thread (running at real-time priority) waits on a
mutex held by a lower-priority thread (e.g., the UI thread), the OS scheduler may not
prioritize waking the audio thread. The lower-priority thread gets preempted by
medium-priority threads, and the audio thread starves. Result: missed audio deadlines,
glitches, dropouts.

**Glitches and Dropouts:** Any operation exceeding the buffer deadline causes the DAW to
either output silence or repeat the previous buffer, producing audible clicks, pops, or
gaps. Users hear this as stuttering or crackling.

**Crashes:** Heap corruption from concurrent non-atomic access, use-after-free from
shared_ptr destructor running on wrong thread, stack unwinding from exceptions -- all
lead to hard crashes, often impossible to reproduce.

**DAW Blacklisting:** Repeated crashes during audio processing cause DAWs to blacklist
your plugin. Users must manually re-enable it, and many will not bother.

### Lock-Free Communication Patterns

**For single values (parameters):**
```cpp
// Store pointers in constructor:
gainParam = apvts.getRawParameterValue("gain");  // returns std::atomic<float>*

// In processBlock -- real-time safe atomic read:
float gain = gainParam->load();
```

**For streams of events (MIDI, metering data):**
- Use `juce::AbstractFifo` or a single-producer single-consumer (SPSC) lock-free FIFO
- Audio thread writes, UI thread reads on a timer
- NEVER have multiple writers or multiple readers on the same FIFO without external
  coordination

**For complex data (presets, wavetables, IR buffers):**
- Prepare new data on a background thread
- Swap a `std::atomic<DataPtr*>` pointer (or use a lock-free triple buffer)
- Old data is freed on the background thread, NEVER on the audio thread
- Consider RCU (Read-Copy-Update) patterns as described in Timur Doumler's ADC 2022 talk

**For metering (audio -> UI):**
- Write peak/RMS values to `std::atomic<float>` from processBlock
- Read them from a `juce::Timer` callback (15-30 Hz is sufficient for visual updates)
- Alternatively, use a lock-free ring buffer for waveform/spectrum display data

### Recommended Architecture (from NTHN_TEMPLATE_PLUGIN)

```
StateManager class:
- Audio thread reads via atomic loads: state->param_value(PARAM::GAIN)
- Message thread writes via: state->set_parameter(id, value)
- UI polls for changes on VBlank callback
- No callbacks from audio thread to UI thread
- All allocations in constructor or prepareToPlay()
```

---

## 2. Plugin Hosting Compatibility

### DAW-Specific Quirks

**Ableton Live:**
- VST3 MIDI-only plugins may fail to load (Ableton requires audio I/O buses)
- Parameter state saved via get/setStateInformation may require opening the plugin
  editor to restore properly in Live 11+
- Preset changes via internal browser are significantly slower for VST3 vs VST2
  (several seconds on macOS)
- Updating JUCE versions can make plugins invisible to Ableton's scanner
- Parameters are displayed sorted, not in registration order -- use
  `AudioProcessorParameterGroup` to control organization

**FL Studio:**
- WebBrowserComponent has two known issues on macOS:
  1. Mouse event "dead spots" where `mouseout`/`pointerout` fail to trigger depending
     on window position
  2. Pressing Tab (which cycles FL Studio panes) destroys and recreates the native
     WebView, loading `about:blank` -- use `.withKeepPageLoadedWhenBrowserIsHidden()`
     to prevent content loss
- Tab cycling between UI panes can destroy/recreate the webview instance

**Logic Pro:**
- Only supports AU format (no VST3 support)
- AU validation (`auval`) is mandatory -- Logic will not load plugins that fail validation
- Right-clicking in an embedded WebBrowserComponent can cause crashes (intermittent,
  especially with larger context menus)
- Four-part version numbers (e.g., "1.0.0.0") cause overflow; use three-part ("1.0.0")
- "Meta parameters" (parameters that change other parameters) need the Meta Param flag
  set, or validation fails
- Parameters must retain their max/default values after being set -- NaN values during
  validation will fail
- Plugins can pass `auval` but still not appear in Logic Pro -- check architecture
  (universal binary for M1+Intel), Info.plist correctness, and AudioComponents registration
- `setCurrentProgram()` may be called AFTER `setStateInformation()` (on Mac), potentially
  overwriting restored state

**Cubase:**
- Calls `setStateInformation()` BEFORE `prepareToPlay()` -- your plugin must handle this
- VST3 hosts may stop calling `processBlock` after ~12 seconds of silence (tail
  optimization) -- return appropriate value from `getTailLengthSeconds()`
- Checks a sparse set of options in `isBusesLayoutSupported()` for sidechains
- Multiple main bus configurations require careful handling

**Pro Tools (AAX):**
- `prepareToPlay()` is called ONLY ONCE, BEFORE both calls to `setStateInformation()`
- AAX signing requires physical iLok dongle access
- PACE cloud signing is the only CI-friendly option

**Reaper:**
- Calls `prepareToPlay()` before `setStateInformation()`
- Very flexible with bus layouts -- will accept configurations other DAWs reject
- Tests edge cases more aggressively than most DAWs

**AudioMulch:**
- Calls: `prepareToPlay()` -> `setStateInformation()` -> `releaseResources()` ->
  `prepareToPlay()` (double initialization)

### Bus Layout Negotiation Pitfalls

- `isBusesLayoutSupported()` must handle ALL possible layout queries, not just your
  preferred layout
- NEVER make supported layouts depend on other plugin parameters or runtime state
- Some DAWs query `isBusesLayoutSupported()` during scanning, before any audio processing
- Side-chain inputs: Cubase always uses default channel count regardless of I/O config
- AU format has issues with multichannel main + sidechain combinations that work fine
  as VST3
- DAWs may NOT call `prepareToPlay()` when bus/channel layout changes (reported as
  recently as 2025)

### Sample Rate and Buffer Size Change Handling

- `prepareToPlay()` can be called multiple times in succession WITHOUT a matching
  `releaseResources()` call
- `releaseResources()` can be called WITHOUT a prior `prepareToPlay()` call
- `releaseResources()` can be called multiple times in succession
- The buffer size passed to `processBlock` is NOT guaranteed to match the value given
  to `prepareToPlay()` -- it can be larger or smaller, and varies between callbacks
- Your code MUST handle variable-sized blocks or you WILL get clicks and crashes
- On sample rate changes, hosts typically call `prepareToPlay()` with the new rate --
  reallocate/reconfigure all DSP accordingly

### Multi-Instance Behavior

- When a DAW loads multiple instances of your plugin, they share the same DLL/dylib
  in memory
- ALL static variables, singletons, and `SharedResourcePointer` instances are shared
  across all instances
- This means: shared singleton state, shared tooltip windows, shared thread pools
- NEVER use singletons for per-instance state
- NEVER use static member variables for per-instance data
- If you must share resources (e.g., thread pool), use proper concurrent data structures
  and reference counting

### Plugin Scanning Issues

- If your plugin crashes during scanning, DAWs will blacklist it
- Constructor must be lightweight -- do NOT load large resources, make network calls,
  or show UI during construction
- JUCE's `PluginDirectoryScanner` maintains a "recently crashed plugins" list
- Some copy-protection schemes (e.g., eLicenser) cause scanning issues
- Plugin binaries with spaces in filenames can cause scanning failures
- Timeout: if your constructor or `getStateInformation` takes too long, the scanner
  may kill the process

---

## 3. Parameter Best Practices

### Parameter Normalization (0-1 Range)

- All plugin parameters are stored internally as normalized 0.0 to 1.0 values
- `NormalisableRange` maps between your display range (e.g., 20 Hz - 20 kHz) and the
  internal 0-1 range
- Use skew factors for perceptually uniform controls (e.g., logarithmic for frequency)
- The host only sees and automates the 0-1 range
- `getRawParameterValue()` returns a `std::atomic<float>*` that contains the
  **denormalized** value in your display range -- this is what you read in processBlock

### Parameter Smoothing to Avoid Zipper Noise

```cpp
// In your voice or processor class:
juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> gainSmoothed;

// In prepareToPlay():
gainSmoothed.reset(sampleRate, 0.02);  // 20ms ramp time

// At the start of processBlock():
gainSmoothed.setTargetValue(gainParam->load());

// Per-sample in the DSP loop:
float smoothedGain = gainSmoothed.getNextValue();
output = input * smoothedGain;
```

- Use **Linear** smoothing for amplitude/gain
- Use **Multiplicative** smoothing for frequency and other logarithmic parameters
- Typical ramp times: 5-50ms depending on parameter sensitivity
- SmoothedValue internally uses a countdown -- when target is reached, `getNextValue()`
  returns the target without computation (efficient)
- You can also use `SmoothedValue::applyGain()` to apply smoothed gain to an entire buffer

### Automation Recording/Playback Compatibility

- Hosts record automation in the normalized 0-1 range
- Parameter changes from the host arrive via `setValueNotifyingHost()` on the message
  thread; your audio thread reads them atomically
- VST3 supports sample-accurate automation -- parameter changes arrive timestamped
  within the audio buffer
- JUCE's APVTS handles most of this automatically, but be aware that parameter
  notifications may involve locks (see the `listenerLock` issue in JUCE's
  `sendValueChangedMessageToListeners`)

### beginChangeGesture / endChangeGesture

```cpp
// When user starts dragging a knob:
param->beginChangeGesture();

// During drag:
param->setValueNotifyingHost(newNormalizedValue);

// When user releases:
param->endChangeGesture();
```

- **CRITICAL for DAW undo systems:** Without gesture bracketing, every tiny parameter
  change creates a separate undo entry
- Required for proper touch/latch automation mode recording
- JUCE's `SliderAttachment` and `ButtonAttachment` handle this automatically
- For custom UI (WebView), you MUST call these explicitly from C++ when the JS side
  signals drag start/end
- Never nest gestures -- one begin must be followed by exactly one end

### Parameter Grouping for DAW Display

```cpp
auto layout = juce::AudioProcessorValueTreeState::ParameterLayout();
auto padGroup = std::make_unique<juce::AudioProcessorParameterGroup>(
    "pad0", "Pad 1", "|",
    std::make_unique<juce::AudioParameterFloat>("pad0_gain", "Gain", ...),
    std::make_unique<juce::AudioParameterChoice>("pad0_engine", "Engine", ...)
);
layout.add(std::move(padGroup));
```

- Groups appear as collapsible sections in DAW parameter lists
- NEVER mutate a group after adding it to the AudioProcessor -- this crashes most hosts
- NEVER add children to a group already added to the processor -- they will be silently
  ignored
- Parameter order within groups matters for DAW display
- Group IDs must be unique across the entire parameter tree

### Thread-Safe Parameter Access

```cpp
// SAFE: In processBlock (audio thread) -- atomic read
float val = paramPtr->load();

// SAFE: From UI thread -- atomic write through APVTS
apvts.getParameter("gain")->setValueNotifyingHost(normalized);

// UNSAFE: Reading ValueTree properties from audio thread
// ValueTree updates happen on message thread with internal locking
// Use getRawParameterValue() instead

// SAFE: Getting a thread-safe state copy (NOT real-time safe)
auto state = apvts.copyState();  // uses locks, message thread only
```

---

## 4. Memory and Performance

### Pre-Allocation Strategies

**In the Constructor:**
- Create all DSP objects (filters, oscillators, envelopes)
- Register all parameters with APVTS
- Store `getRawParameterValue()` pointers for audio-thread access
- Set up any data structures that don't depend on sample rate

**In prepareToPlay():**
- Call `getProcessingPrecision()` to determine float vs double allocation
- Resize all internal buffers based on the actual sample rate and max block size
- Reset filter coefficients for the new sample rate
- Reset SmoothedValue instances with `reset(sampleRate, rampTimeSeconds)`
- Reinitialize delay lines, reverb buffers, etc.
- This method may be called multiple times -- make it idempotent (safe to re-call)

**In processBlock():**
- ZERO allocations
- Only read pre-allocated buffers and atomic parameter values
- Only write to pre-allocated output buffers

### Buffer Size Assumptions

```cpp
// WRONG:
void processBlock(juce::AudioBuffer<float>& buffer, ...) {
    jassert(buffer.getNumSamples() == expectedBlockSize);  // WILL FAIL
}

// RIGHT:
void processBlock(juce::AudioBuffer<float>& buffer, ...) {
    const int numSamples = buffer.getNumSamples();  // Could be anything: 1 to 8192+
    for (int i = 0; i < numSamples; ++i) {
        // Process sample by sample, or in chunks
    }
}
```

- Various hosts send arbitrary block sizes, including single samples
- The value passed to `prepareToPlay` is an ESTIMATE, not a guarantee
- Some hosts change block sizes between callbacks
- For FFT-based processing, maintain an internal accumulation buffer and report latency
  to the host via `setLatencySamples()`

### Denormal Prevention

```cpp
void processBlock(juce::AudioBuffer<float>& buffer, ...) {
    juce::ScopedNoDenormals noDenormals;  // ALWAYS first line
    // ... DSP code ...
}
```

- `ScopedNoDenormals` sets FTZ (Flush To Zero) and DAZ (Denormals Are Zero) CPU flags
  on x86 via MXCSR register, and enables flush-to-zero on ARM
- Denormalized floats cause 10-100x CPU slowdowns in feedback loops (filters, reverbs,
  delay lines)
- The RAII scope restores previous register state on exit
- This is sufficient for most cases -- additional measures are rarely needed
- Ensure your 32-bit builds are compiled with SSE2 enabled (modern JUCE defaults handle
  this)
- For extra safety in feedback paths, you can add a tiny DC offset (1e-25f) to prevent
  signals from decaying to denormal range

### CPU Usage Profiling

- Use platform profilers: Instruments (macOS), VTune/Superluminal (Windows), perf (Linux)
- Measure worst-case time of processBlock, not average -- real-time requires worst-case
  guarantees
- Profile at the smallest buffer size your target DAWs use (typically 32 or 64 samples)
- JUCE 7+ includes SIMD optimizations that provide ~30% improvement over JUCE 6 for
  common operations
- Use `juce::FloatVectorOperations` for bulk operations (add, multiply, copy) -- these
  use SIMD automatically
- Wavetable synthesis is dramatically cheaper than real-time function evaluation
- Pre-compute filter coefficients when parameters change, not per-sample

### What Goes Where

| Operation | Constructor | prepareToPlay | processBlock |
|-----------|:-----------:|:-------------:|:------------:|
| Create DSP objects | Yes | Resize only | NEVER |
| Register parameters | Yes | NEVER | NEVER |
| Allocate buffers | Initial size | Resize for SR | NEVER |
| Reset filters | No | Yes | NEVER |
| Read parameters | No | Optional | Yes (atomic) |
| Write audio output | No | No | Yes |
| File I/O | No | No | NEVER |
| Logging/Debug | Yes | Yes | NEVER |

---

## 5. State Persistence

### getStateInformation / setStateInformation Gotchas

**Threading:**
- These methods can be called from ANY thread -- message thread, audio thread, or a
  random background thread (confirmed on GarageBand iOS AUv3)
- They may be called CONCURRENTLY with `processBlock`
- The APVTS `copyState()` method uses internal locks and is NOT real-time safe
- If processBlock reads state that setStateInformation modifies, use atomic flags or
  lock-free patterns

**Calling Order (varies by DAW):**
| DAW | Order |
|-----|-------|
| Reaper | prepareToPlay -> setStateInformation |
| Cubase | setStateInformation -> prepareToPlay |
| Pro Tools | prepareToPlay -> setStateInformation (x2) |
| AudioMulch | prepareToPlay -> setStateInformation -> releaseResources -> prepareToPlay |
| Standalone | setStateInformation -> prepareToPlay |
| GarageBand iOS | Both on background threads, order varies |

**Key Design Principle:** Your plugin MUST work correctly regardless of calling order.
Initialize all state to valid defaults in the constructor. Never assume prepareToPlay
has been called when setStateInformation runs, and vice versa.

### Forward/Backward Compatibility of Saved State

```cpp
void getStateInformation(juce::MemoryBlock& destData) override {
    auto state = apvts.copyState();
    // Add version info
    state.setProperty("pluginVersion", JucePlugin_VersionString, nullptr);
    auto xml = state.createXml();
    copyXmlToBinary(*xml, destData);
}

void setStateInformation(const void* data, int sizeInBytes) override {
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml != nullptr) {
        auto version = xml->getStringAttribute("pluginVersion", "1.0.0");
        // Migration logic based on version
        if (versionLessThan(version, "2.0.0")) {
            migrateFromV1(*xml);
        }
        auto tree = juce::ValueTree::fromXml(*xml);
        apvts.replaceState(tree);
    }
}
```

- ALWAYS include a version number in your saved state
- ALWAYS handle missing parameters gracefully (new params get defaults)
- ALWAYS handle extra/renamed parameters gracefully (old params are ignored)
- NEVER change the meaning of a parameter ID between versions
- Consider a migration function chain: v1->v2->v3 rather than direct v1->v3
- Test loading states from every previous version you have shipped

### What to Do When Parameters Change Between Versions

- New parameters: Register with sensible defaults; they won't be in old saved states,
  so the default is what users get
- Removed parameters: Silently ignore them in setStateInformation; APVTS handles this
- Renamed parameters: Provide migration in setStateInformation that maps old ID -> new ID
- Changed ranges: Map old normalized values to new ranges in migration code
- Changed parameter types (float -> choice): Requires explicit migration logic

### Preset Portability Across Platforms

- Use XML or JSON for state -- both are text-based and platform-independent
- Avoid storing file paths in presets (path separators differ between OS)
- Avoid storing platform-specific binary data
- Float precision: use enough decimal places in XML to avoid rounding differences
- Test preset loading across macOS, Windows, and (if applicable) Linux

---

## 6. UI Thread Safety

### Timer-Based UI Updates vs AsyncUpdater

**juce::Timer (Recommended for Metering):**
```cpp
class MeterComponent : public juce::Component, public juce::Timer {
    void timerCallback() override {
        float level = processorRef.getCurrentLevel();  // reads std::atomic<float>
        if (level != lastLevel) {
            lastLevel = level;
            repaint();
        }
    }
};
```
- Poll at 15-30 Hz for visual updates (human eye can't perceive faster)
- Reads atomic values -- no locks needed
- Only repaint when values actually change

**juce::AsyncUpdater:**
- `triggerAsyncUpdate()` is mostly safe to call from the audio thread, but earlier
  versions of JUCE had implementations where it could malloc
- Use with caution -- prefer timer-based polling for metering
- Good for infrequent, non-time-critical notifications (e.g., preset loaded)

**VBlank Callback (Modern Approach):**
- Ties UI updates to display refresh rate
- More efficient than fixed-rate timers
- Used by the NTHN_TEMPLATE_PLUGIN StateManager pattern

### Safe Ways to Read Audio Thread Data for Metering

1. **std::atomic<float>** for single values (peak level, RMS, gain reduction)
2. **Lock-free SPSC FIFO** for waveform or spectrum data streams
3. **Triple buffer** for complex state snapshots (the audio thread writes to one buffer
   while the UI reads another; a third is the "latest complete" buffer)
4. NEVER read non-atomic shared memory from the UI thread without synchronization

### WebView-Specific Threading Concerns

**JUCE 8 WebBrowserComponent:**
- `evaluateJavascript()` callback is called on the message thread
- Native functions registered via `withNativeFunction()` can be called from ANY thread
- Calling `evaluateJavascript()` or `emitEventIfBrowserIsVisible()` BEFORE the first
  page finishes loading causes an infinite loop that freezes the DAW (Windows, fixed
  Jan 2025 on develop branch)
- Multiple WebView instances created simultaneously can deadlock on Windows (WebView2
  creation queuing bug, also fixed Jan 2025)
- Use `.withKeepPageLoadedWhenBrowserIsHidden()` to prevent FL Studio tab-cycling from
  destroying your WebView content
- Right-clicking in WebView inside Logic Pro can crash (intermittent)

**WebView2 on Windows:**
- Pre-installed on all Windows 11 machines
- Most Windows 10 machines received it via update in mid-2022
- Falls back to IE if WebView2 is not available (useless for modern web UIs)
- Use `JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING` to statically link the loader DLL
- User Data Folder must be configured properly for the WebView to function
- Consider bundling the WebView2 bootstrapper in your installer

**macOS WebKit:**
- Intermittent crashes in WebKit's process throttler (`EXC_BREAKPOINT` / `SIGTRAP`)
  reported with JUCE 8 on macOS
- These are WebKit-internal crashes, not directly controllable by plugin code

### Resize Handling

```cpp
// In PluginEditor constructor:
setResizable(true, true);
setResizeLimits(600, 400, 1920, 1080);
getConstrainer()->setFixedAspectRatio(1.5);  // optional

// Store size in processor state so it persists:
void resized() override {
    processor.editorWidth = getWidth();
    processor.editorHeight = getHeight();
}
```

- Pass different min/max sizes to mark the editor as resizable by the host
- `ComponentBoundsConstrainer` enforces limits and aspect ratios
- `setBounds()` bypasses constraint checks -- only user/host resizing is constrained
- Some DAWs have maximum plugin window sizes -- test in all target hosts
- Save editor dimensions in plugin state for persistence across sessions

---

## 7. VST3/AU Format-Specific Constraints

### VST3 Bus Activation/Deactivation

- VST3 supports dynamic bus activation/deactivation at runtime
- Hosts can enable/disable input and output buses independently
- Your `processBlock` may receive disconnected buses as silence buffers
- Disconnected output buses receive "nirvana" buffers (write is discarded)
- `isBusesLayoutSupported()` is called during scanning AND at runtime -- it must be
  deterministic (always return the same result for the same input)
- `getTailLengthSeconds()` tells the host how long your plugin produces output after
  input stops; return `std::numeric_limits<double>::infinity()` for infinite tails
  (reverbs, delays)
- VST3 silence flags: check `buffer.isClear()` to skip processing of silent buffers
  (optimization); in bypass mode, forward silence flags to output

### VST3 Bypass

- VST3 bypass is a parameter (not a separate API call)
- Your processBlock continues to be called during bypass
- You must handle artifact-free switching (crossfade between dry and wet)
- When input and output buffer pointers are identical AND latency is zero, copying
  input to output is unnecessary during bypass
- Some hosts rely on getTailLengthSeconds to determine when to stop calling processBlock
  after the signal goes silent

### AU Validation Requirements (auval)

Run: `auval -a` (list all) or `auval -v aufx YourF YourM` (validate specific plugin)

Common auval failures:
- Parameter values not matching after set/get cycle (rounding errors, NaN values)
- Missing or invalid manufacturer/subtype/type codes
- Version number overflow (use 3-part version: "1.0.0")
- Bus layout issues (multichannel + sidechain combinations)
- Parameters that modify other parameters without Meta flag
- Crash during render test (often out-of-bounds array access)

**AU-specific requirements:**
- AU format does not support VST3-style dynamic bus activation
- Bus layouts are negotiated at instantiation time and are more rigid
- Logic Pro requires AU validation to pass before the plugin appears in the menu
- AU plugins on macOS must be properly registered with the AudioComponent system

### Side-Chain Bus Requirements

```cpp
// In constructor:
AudioProcessor(BusesProperties()
    .withInput("Input", juce::AudioChannelSet::stereo(), true)
    .withInput("Sidechain", juce::AudioChannelSet::mono(), false)  // disabled by default
    .withOutput("Output", juce::AudioChannelSet::stereo(), true))

// In isBusesLayoutSupported():
bool isBusesLayoutSupported(const BusesLayout& layouts) const override {
    // Main I/O must match
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
    // Sidechain can be mono, stereo, or disabled
    auto sc = layouts.getChannelSet(true, 1);  // input bus index 1
    if (!sc.isDisabled() && sc != juce::AudioChannelSet::mono()
        && sc != juce::AudioChannelSet::stereo())
        return false;
    return true;
}
```

---

## 8. Common Anti-Patterns / "What NOT to Do"

### Anti-Pattern 1: Allocating in processBlock

```cpp
// WRONG -- allocates on every callback
void processBlock(AudioBuffer<float>& buffer, MidiBuffer& midi) override {
    std::vector<float> temp(buffer.getNumSamples());  // HEAP ALLOCATION!
    String debugMsg = "Processing " + String(buffer.getNumSamples());  // ALLOCATION!
}

// RIGHT -- pre-allocated
class MyProcessor {
    std::vector<float> tempBuffer;  // member variable
    void prepareToPlay(double sr, int maxBlock) override {
        tempBuffer.resize(maxBlock);  // allocate here
    }
    void processBlock(AudioBuffer<float>& buffer, MidiBuffer& midi) override {
        // use tempBuffer directly, no allocation
    }
};
```

### Anti-Pattern 2: Using std::shared_ptr for Audio Objects

```cpp
// WRONG -- atomic refcount operations on audio thread
std::shared_ptr<Wavetable> currentTable;
void processBlock(...) {
    auto table = currentTable;  // atomic increment -- non-deterministic!
    // ... use table ...
}  // atomic decrement + possible deallocation on audio thread!

// RIGHT -- atomic raw pointer swap
std::atomic<Wavetable*> currentTable;
void processBlock(...) {
    auto* table = currentTable.load();
    // ... use table ...  (no ref counting, no deallocation)
}
```

### Anti-Pattern 3: Singletons and Static State

```cpp
// WRONG -- shared across all plugin instances
static int instanceCount = 0;
static std::map<String, Preset> presetCache;  // shared, not thread-safe

// RIGHT -- per-instance state
class MyProcessor {
    int myInstanceId;
    std::map<String, Preset> myPresetCache;  // each instance has its own
};
```

### Anti-Pattern 4: Assuming Fixed Calling Order

```cpp
// WRONG -- assumes prepareToPlay called before setStateInformation
void setStateInformation(const void* data, int size) override {
    // Uses sampleRate set in prepareToPlay -- may be uninitialized!
    recalculateCoefficients(savedCutoff, sampleRate);
}

// RIGHT -- defer coefficient calculation
void setStateInformation(const void* data, int size) override {
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
    coefficientsNeedUpdate = true;  // flag for processBlock
}
void processBlock(...) override {
    if (coefficientsNeedUpdate.exchange(false)) {
        recalculateCoefficients(cutoffParam->load(), getSampleRate());
    }
}
```

### Anti-Pattern 5: Mutex in processBlock (Even try_lock)

```cpp
// WRONG -- even try_lock is unsafe (unlock() is a system call)
void processBlock(...) override {
    std::unique_lock<std::mutex> lock(dataMutex, std::try_to_lock);
    if (lock.owns_lock()) {
        // ... use shared data ...
    }  // ~unique_lock calls unlock() -- SYSTEM CALL on audio thread!
}

// RIGHT -- use atomics or lock-free FIFO
void processBlock(...) override {
    auto* data = sharedData.load(std::memory_order_acquire);
    // ... use data -- no locking whatsoever ...
}
```

### Anti-Pattern 6: Not Handling Variable Buffer Sizes

```cpp
// WRONG -- assumes fixed buffer size
float delayLine[512];  // hardcoded to expected buffer size
void processBlock(AudioBuffer<float>& buffer, ...) {
    for (int i = 0; i < 512; ++i) {  // buffer might have 128 or 2048 samples!
        delayLine[i] = buffer.getSample(0, i);
    }
}
```

### Anti-Pattern 7: Logging/Debugging Left in Release

```cpp
// WRONG -- DBG and Logger calls in processBlock
void processBlock(...) override {
    DBG("Processing block of size: " + String(buffer.getNumSamples()));
    // DBG allocates strings and may do I/O
}
```

### Anti-Pattern 8: WebView evaluateJavascript Before Page Load

```cpp
// WRONG -- causes infinite loop / DAW freeze (especially with multiple instances)
MyEditor::MyEditor(MyProcessor& p) : processor(p) {
    webView.evaluateJavascript("initializeUI()");  // page hasn't loaded yet!
}

// RIGHT -- wait for page load
void pageFinishedLoading() {
    webView.evaluateJavascript("initializeUI()");  // safe after load
}
```

### Anti-Pattern 9: Mutating Parameter Groups After Registration

```cpp
// WRONG -- crashes hosts
auto& group = *processor.getParameterTree().getSubgroup(0);
group.addChild(std::make_unique<AudioParameterFloat>(...));  // CRASH!
```

### Things That Work in Development But Fail in Production

1. **Single-threaded testing:** Race conditions only manifest under real multi-core load
   with DAW audio threads active
2. **Debug builds:** Assertions hang CI, optimizer changes expose undefined behavior in
   release builds
3. **Single instance:** Singleton bugs only appear with multiple instances
4. **Fixed buffer size:** Your studio uses 256 samples; a user runs at 32 or 2048
5. **Single sample rate:** Works at 44.1k, breaks at 96k (filter coefficients become
   unstable, buffer sizes change)
6. **One DAW:** Works in Reaper, crashes in Logic due to AU validation
7. **One OS:** macOS build works, Windows build crashes due to WebView2 absence

### PluginVal Strictness Guide

- **Level 1-4:** Quick smoke tests, basic crash detection
- **Level 5:** Minimum recommended for host compatibility; runs VST3 validator
- **Level 5+:** Runs `auval` for AU plugins on macOS
- **Level 6-9:** Longer parameter fuzz tests, state restoration, edge cases
- **Level 10:** Maximum strictness -- extended fuzz testing, randomized parameters
- Results may vary between runs (randomized testing) -- use `--random-seed` to reproduce
- Common failures: state restoration mismatch, bypass parameter not restored, parameter
  listener memory issues, crashes during rapid parameter changes

---

## 9. Distribution and Deployment

### Code Signing Requirements

**macOS:**
- Apple Developer Program membership: $99/year
- Approval takes 1-2 days; business enrollment requires D-U-N-S number (several days)
- Sign with `codesign` tool using a Developer ID Application certificate
- Notarize with `notarytool` (replaced `altool`, which was deprecated Fall 2023)
- You cannot staple a `.zip` file -- use `.dmg` or `.pkg` for stapled distribution
- Apple certificates expire in one year -- add calendar reminders
- Different certificates for binaries vs installers
- Must acknowledge new developer agreements when Apple releases them, or notarization
  stops working silently

**Windows (2024-2025 Options):**

| Method | Cost | Instant SmartScreen? | CI/CD Friendly? | Requirements |
|--------|------|:-------------------:|:---------------:|-------------|
| OV Certificate (USB dongle) | $200-300/year | No (reputation needed) | No (dongle) | Business identity |
| EV Certificate (USB dongle) | $300-400/year | Mostly | No (dongle) | Stricter validation |
| Cloud KMS (AWS/Azure) | Cert cost + KMS fees | Same as cert type | Yes | Same as cert type |
| Azure Trusted Signing | $9.99/month | Yes (instant) | Yes | 3+ year old business OR individual; US/Canada only (as of April 2025) |

**Azure Trusted Signing** is the recommended option for 2025:
- Identity verification takes under 15 minutes
- Provides instant SmartScreen reputation (no building trust over time)
- Native CI/CD integration
- Cheapest annual cost (~$120/year)
- Limitation: currently restricted to US/Canada until General Availability

### macOS Notarization Process

```bash
# 1. Sign the plugin bundle
codesign --force --deep --sign "Developer ID Application: Your Name (TEAMID)" \
    --options runtime --timestamp \
    "build/YourPlugin.vst3"

# 2. Create a zip for notarization submission
ditto -c -k --keepParent "build/YourPlugin.vst3" "YourPlugin.zip"

# 3. Submit for notarization
xcrun notarytool submit "YourPlugin.zip" \
    --apple-id "you@email.com" \
    --password "app-specific-password" \
    --team-id "TEAMID" \
    --wait

# 4. Staple the ticket (for .dmg or .pkg, not .zip)
xcrun stapler staple "YourPlugin.dmg"
```

### Installer Best Practices

**macOS:**
- `.pkg` installer is preferred for plugins (handles `/Library/Audio/Plug-Ins/` paths)
- `.dmg` is a compromise -- user drags to install location
- Include both VST3 and AU in the same installer with optional components
- Sign the installer separately from the plugins

**Windows:**
- InnoSetup or WiX are common choices
- Install VST3 to: `C:\Program Files\Common Files\VST3\`
- Bundle WebView2 bootstrapper if using WebView UI:
  ```
  [Files]
  Source: "MicrosoftEdgeWebview2Setup.exe"; DestDir: "{tmp}"; Flags: deleteafterinstall
  [Run]
  Filename: "{tmp}\MicrosoftEdgeWebview2Setup.exe"; Parameters: "/silent /install"
  ```
- Sign the installer executable as well as the plugin binaries

### WebView2 Runtime on Windows

- Pre-installed on Windows 11
- Most Windows 10 machines have it via updates (mid-2022)
- **Evergreen Runtime** (auto-updating) is recommended over Fixed Version
- If not present, JUCE falls back to IE (which cannot run modern JS frameworks)
- Options for handling missing WebView2:
  1. Bundle the bootstrapper in your installer (recommended)
  2. Show a native JUCE fallback UI with a message to install WebView2
  3. Use `JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING` to avoid runtime DLL dependency
- Static linking of WebView2Loader.dll avoids the need to ship the DLL separately

### AAX-Specific Distribution

- Requires physical iLok dongle for signing with PACE WrapTool
- No automated cloud signing unless using PACE cloud (enterprise product)
- Self-hosted CI runners with local iLok access is the workaround
- Consider whether AAX is worth the effort for your target market

### CI/CD for Audio Plugins

- Use [Pamplejuce](https://github.com/sudara/pamplejuce) as a GitHub Actions template
  (JUCE 8, Catch2, pluginval, notarization, Azure Trusted Signing)
- macOS builds consume 10x the GitHub Actions budget (1 actual = 10 billed minutes)
- Typical macOS build + test + notarize: ~15 minutes
- Add timeouts to all CI steps (especially code signing / notarization API calls)
- Run pluginval at strictness level 5+ in CI on every commit
- Allocate ~10% of development time to CI pipeline maintenance
- Audio development's golden rule: NEVER break customer projects

---

## Quick Reference: The 10 Commandments of Audio Plugin Development

1. **Thou shalt not allocate memory on the audio thread.**
2. **Thou shalt not acquire locks on the audio thread.**
3. **Thou shalt not perform I/O on the audio thread.**
4. **Thou shalt handle variable buffer sizes and sample rates.**
5. **Thou shalt not assume any calling order between setStateInformation and prepareToPlay.**
6. **Thou shalt version thy saved state and handle migration.**
7. **Thou shalt not use singletons or static state for per-instance data.**
8. **Thou shalt test in every target DAW, not just thy favorite.**
9. **Thou shalt run pluginval at level 5+ before every release.**
10. **Thou shalt code-sign and notarize for both macOS and Windows.**

---

## Sources

### Audio Thread & Real-Time Safety
- [Ross Bencina: Real-time audio programming 101](http://www.rossbencina.com/code/real-time-audio-programming-101-time-waits-for-nothing)
- [Timur Doumler: Using locks in real-time audio processing, safely](https://timur.audio/using-locks-in-real-time-audio-processing-safely)
- [Timur Doumler: Thread synchronisation with RCU (ADC 2022)](https://conference.audio.dev/thread-synchronisation-in-real-time-audio-processing-with-rcu-read-copy-update-timur-doumler-adc/)
- [JUCE: Real-time programming in audio development](https://juce.com/posts/real-time-programming-in-audio-development/)
- [JUCE Forum: Understanding Lock in Audio Thread](https://forum.juce.com/t/understanding-lock-in-audio-thread/60007)
- [JUCE Forum: Mutex in the processBlock?](https://forum.juce.com/t/mutex-in-the-processblock/53590)
- [JUCE Forum: Reading/writing values lock free to/from processBlock](https://forum.juce.com/t/reading-writing-values-lock-free-to-from-processblock/50947)
- [NTHN Template Plugin (real-time safe architecture)](https://github.com/ncblair/NTHN_TEMPLATE_PLUGIN)
- [Nathan Blair: Developing Audio Plugins (thesis)](https://nthnblair.com/thesis/)

### DAW Compatibility
- [JUCE Forum: VST3 MIDI Plugins Won't Load in Ableton Live](https://forum.juce.com/t/vst3-midi-plugins-wont-load-in-ableton-live/36323)
- [JUCE Forum: Ableton Live VST3 parameter changes slow](https://forum.juce.com/t/ableton-live-vst3-parameter-changes-slow/50014)
- [JUCE Forum: VST3 plugin parameters on Ableton Live (sorted)](https://forum.juce.com/t/vst3-plugin-parameters-on-ableton-live-sorted/58536)
- [JUCE Forum: Calling order of setStateInformation and prepareToPlay](https://forum.juce.com/t/calling-order-of-setstateinformation-and-preparetoplay/28834)
- [JUCE Forum: setStateInformation / prepareToPlay](https://forum.juce.com/t/setstateinformation-preparetoplay/59182)
- [JUCE Forum: ProTools - prepareToPlay only called once](https://forum.juce.com/t/protools-preparetoplay-only-called-once-before-setstateinformation/36061)
- [JUCE Forum: Logic Pro not validating plugin due to Meta parameter](https://forum.juce.com/t/logic-pro-not-validating-plugin-due-to-meta-parameter/50649)
- [JUCE Forum: AU plugin version in Logic Pro X](https://forum.juce.com/t/au-plugin-version-in-logic-pro-x/46992)
- [JUCE Forum: DAW does not call prepareToPlay when bus/channel layout changes](https://forum.juce.com/t/daw-does-not-call-preparetoplay-when-bus-channel-layout-changes/68263)

### Parameters
- [JUCE: AudioProcessorParameter Class Reference](https://docs.juce.com/master/classAudioProcessorParameter.html)
- [JUCE: AudioProcessorValueTreeState Class Reference](https://docs.juce.com/master/classjuce_1_1AudioProcessorValueTreeState.html)
- [JUCE: SmoothedValue Class Reference](https://docs.juce.com/master/classSmoothedValue.html)
- [JUCE Forum: beginChangeGesture/endChangeGesture improvement](https://forum.juce.com/t/fr-beginchangegesture-endchangegesture-improvement/43387)
- [JUCE Forum: getRawParameterValue returns std::atomic](https://forum.juce.com/t/breaking-change-audioprocessorvaluetreestate-getrawparametervalue-now-returns-a-std-atomic-float-instead-of-a-float/38492)
- [GetDunne Wiki: JUCE and parameter automation](https://www.getdunne.net/wiki/doku.php?id=juce_and_parameter_automation)

### State Persistence
- [JUCE Forum: When to use getStateInformation / setStateInformation](https://forum.juce.com/t/when-to-use-getstateinformation-setstateinformation/47520)
- [JUCE Forum: Are getStateInformation() and setStateInformation() always called on the audio thread?](https://forum.juce.com/t/are-getstateinformation-and-setstateinformation-always-called-on-the-audio-thread/53467)
- [JUCE Forum: Synchronizing set/getStateInformation and processBlock](https://forum.juce.com/t/synchronizing-set-getstateinformation-and-processblock/65750)
- [JUCE Forum: Best practices for handling setStateInformation on background thread](https://forum.juce.com/t/best-practices-for-handling-setstateinformation-on-background-thread/62842)

### WebView
- [JUCE: JUCE 8 Feature Overview: WebView UIs](https://juce.com/blog/juce-8-feature-overview-webview-uis/)
- [JUCE Forum: WebView Freezes DAW](https://forum.juce.com/t/br-webview-freezes-daw/64917)
- [GitHub Issue: Bad WebBrowserComponent behavior in FL Studio on macOS](https://github.com/juce-framework/JUCE/issues/1577)
- [JUCE Forum: WebKit ProcessThrottler Crash in JUCE 8](https://forum.juce.com/t/webkit-processthrottler-crash-in-juce-8-webview-plugin-macos/68055)
- [JUCE Forum: WebView2 setup](https://forum.juce.com/t/webview2-setup/44294)
- [JUCE Forum: WebView2 and Inno Setup](https://forum.juce.com/t/webview2-and-inno-setup/66223)

### Bus Layouts
- [JUCE: Configuring the right bus layouts for your plugins](https://juce.com/tutorials/tutorial_audio_bus_layouts/)
- [JUCE Forum: Issues with sidechain channel configuration in VST3 / Cubase](https://forum.juce.com/t/issues-with-sidechain-channel-configuration-in-vst3-cubase/38134)
- [JUCE Forum: AU ignores isBusesLayoutSupported](https://forum.juce.com/t/au-ignores-isbuseslayoutsupported-only-shows-stereo-despite-vst3-working-correctly/68058)

### Validation & Testing
- [Pluginval GitHub Repository](https://github.com/Tracktion/pluginval)
- [Melatonin: Pluginval is a plugin dev's best friend](https://melatonin.dev/blog/pluginval-is-a-plugin-devs-best-friend/)
- [Steinberg: VST 3 Plug-in Test Host](https://steinbergmedia.github.io/vst3_dev_portal/pages/What+is+the+VST+3+SDK/Plug-in+Test+Host.html)
- [Steinberg: VST3 Processing FAQ](https://steinbergmedia.github.io/vst3_dev_portal/pages/FAQ/Processing.html)

### Denormals & Performance
- [JUCE Forum: State of the Art Denormal Prevention](https://forum.juce.com/t/state-of-the-art-denormal-prevention/16802)
- [KVR Forum: Are denormals still an issue?](https://www.kvraudio.com/forum/viewtopic.php?t=575799)
- [JUCE Forum: Best practices for audio processing independent of buffer size](https://forum.juce.com/t/best-practices-for-audio-processing-independent-of-buffer-size/42976)
- [Real-Time C++ Audio Processing: Benchmarking JUCE 7 in 2025](https://markaicode.com/cpp-audio-processing-juce-7-benchmarks-2025/)

### Distribution & Code Signing
- [Moonbase: Code signing audio plugins in 2025, a round-up](https://moonbase.sh/articles/code-signing-audio-plugins-in-2025-a-round-up/)
- [Melatonin: How to code sign and notarize macOS audio plugins in CI](https://melatonin.dev/blog/how-to-code-sign-and-notarize-macos-audio-plugins-in-ci/)
- [Pamplejuce: JUCE Plugin CI template](https://github.com/sudara/pamplejuce)
- [Moonbase: Continuous Integration for Audio Plugins - Tips, tricks, gotchas](https://moonbase.sh/articles/continuous-integration-for-audio-plugins-tips-tricks-gotchas/)
- [Microsoft: Distribute your app and the WebView2 Runtime](https://learn.microsoft.com/en-us/microsoft-edge/webview2/concepts/distribution)
- [JUCE Forum: Prepare plugins for distribution on macOS](https://forum.juce.com/t/prepare-plugins-for-distribution-on-macos-notarization-code-signing-etc/53124)

### Multi-Instance & Singletons
- [JUCE Forum: Singleton instance shared between plugin instances](https://forum.juce.com/t/singleton-instance-shared-between-plugin-instances/39867)
- [JUCE Forum: Dealing with concurrency between plugin instances](https://forum.juce.com/t/dealing-with-concurrency-between-plugin-instances/61216)

### Resize
- [JUCE Forum: Resizable Plugin - how to?](https://forum.juce.com/t/resizable-plugin-how-to/45043)
- [JUCE Forum: AudioProcessorEditor allowHostToResize](https://forum.juce.com/t/audioprocessoreditor-allowhosttoresize/68210)
