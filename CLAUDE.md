# CLAUDE.md — Engine Drum Kit

## Project Overview

Engine Drum Kit is a professional drum synthesizer VST3/AU plugin built with JUCE 8.
It maps thermodynamic engine stroke phases (intake, compression, power, exhaust) to
synthesized percussion across four engine families: piston, rotary, turbine, and Stirling.

## Architecture

Read these files FIRST before writing any code:
- `plugins/EngineDrumKit/.ideas/architecture-spec.md` — class hierarchy, DSP signal flow, voice allocation
- `plugins/EngineDrumKit/.ideas/parameter-spec.md` — all 495 parameters with exact IDs and ranges
- `plugins/EngineDrumKit/.ideas/design-spec.md` — CAD/blueprint visual system, layout, colors
- `plugins/EngineDrumKit/.ideas/creative-brief.md` — sonic identity and engine family descriptions

## Key Design Decisions

- **UI framework**: WebView (JUCE 8 WebBrowserComponent), NOT Visage/native C++
- **3D visualization**: Three.js wireframe line art in the WebView
- **Parameter convention**: `pad{N}_{paramName}` where N=0–15, plus `master_{paramName}`
- **Engine swapping**: factory pattern — `createEngine(EngineType)` returns `std::unique_ptr<SynthEngine>`
- **Voice architecture**: single `juce::Synthesiser` with heterogeneous voices, NOT multiple synthesiser instances
- **Per-pad buses**: continuous effect buses that persist beyond voice lifetime
- **C++ ↔ JS bridge**: `WebBrowserComponent::Options::withNativeFunction()` for bidirectional communication

## Source File Organization

```
Source/
├── PluginProcessor.h/.cpp          (AudioProcessor, APVTS setup, master effects)
├── PluginEditor.h/.cpp             (WebBrowserComponent host)
├── DSP/
│   ├── SynthEngine.h               (abstract base class)
│   ├── DrumVoice.h/.cpp            (voice with engine + envelopes + filter)
│   ├── DrumPadSound.h/.cpp         (MIDI note → pad routing)
│   ├── DrumSynthesiser.h/.cpp      (choke groups, voice allocation)
│   ├── PadBus.h/.cpp               (per-pad saturation, bitcrush, sends)
│   ├── Engines/
│   │   ├── PistonEngine.h/.cpp     (4 stroke types: noise+sine, comb, FM, filtered noise)
│   │   ├── RotaryEngine.h/.cpp     (3-phase overlapping oscillators)
│   │   ├── TurbineEngine.h/.cpp    (layered noise + BPF + sine)
│   │   └── StirlingEngine.h/.cpp   (displacement sine + mechanical clicks)
│   └── Effects/
│       ├── MasterEffects.h/.cpp    (comp, EQ, reverb, delay, limiter chain)
│       └── Bitcrusher.h/.cpp       (sample rate + bit depth reduction)
├── UI/
│   ├── WebView/                    (empty — UI is in Resources/webview/)
│   └── Components/                 (any native JUCE fallback components)
└── Presets/
    └── PresetManager.h/.cpp        (XML preset load/save/browse)
```

## Build Commands

```bash
# Configure
cmake -B build -DCMAKE_BUILD_TYPE=Release

# Build
cmake --build build --config Release

# The VST3 output will be in build/plugins/EngineDrumKit/EngineDrumKit_artefacts/
```

## Implementation Order

1. PluginProcessor with APVTS (all 495 params registered)
2. SynthEngine base class + PistonEngine (power stroke only — the kick)
3. DrumVoice + DrumPadSound + DrumSynthesiser (single pad working)
4. PluginEditor with WebBrowserComponent loading index.html
5. C++ ↔ JS bridge (parameter sync both directions)
6. WebView UI: pad grid, knob controls, parameter display
7. Remaining PistonEngine strokes (exhaust, intake, compression)
8. PadBus effects (saturation, bitcrush, sends)
9. MasterEffects chain
10. Three.js 3D viewport (piston wireframe model)
11. RotaryEngine, TurbineEngine, StirlingEngine
12. Remaining 3D models (rotary, turbine, stirling)
13. Preset system
14. Polish: animations, responsiveness, metering

## Code Style

- C++20
- `juce::` namespace prefix (no `using namespace juce`)
- PascalCase for classes, camelCase for methods/variables
- Header-only where practical for small utilities
- `#pragma once` for include guards
- Comments: brief and functional, no boilerplate headers
- DSP inner loops: no allocations, no virtual calls, no branching where avoidable
