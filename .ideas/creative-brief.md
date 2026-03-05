# Engine Drum Kit — Creative Brief

## Concept

Engine Drum Kit is a drum synthesizer that maps thermodynamic engine stroke phases to percussion synthesis. Each cylinder, rotor chamber, or turbine stage becomes an independent drum voice. The metaphor is literal: combustion = kick, exhaust = snare, intake = hi-hat, compression = tom. But the controls go deep — bore, stroke, RPM, compression ratio, valve timing — real engine parameters that shape real synthesis parameters.

This is not a toy or novelty. It is a professional-grade instrument for sound designers, electronic producers, and film/game composers who want physically-grounded, mechanically-coherent percussion that no sample library can provide.

## Sonic Identity

- **Industrial**: metallic, mechanical, precise transients
- **Physical**: every parameter maps to a real thermodynamic property
- **Scalable**: a single-cylinder engine produces sparse, punchy hits; a W16 produces dense, layered walls
- **Organic**: physical modeling creates natural variation — no two hits identical when humanize > 0

## Engine Families

### Piston (I4, V6, V8, W12, W16, Flat-4)
- Rhythmic, pulsing — discrete firing events with clear attack/decay
- Fundamental freq = RPM / 120 Hz (four-stroke)
- More cylinders = smoother, denser texture
- V8 rumble, I4 buzz, W16 continuous roar
- Bank angle affects stereo field and harmonic beating

### Rotary (Wankel, 1–3 rotors)
- Near-continuous tone above ~4000 RPM equivalent
- 3 power events per rotor revolution
- Smoother, more tonal than piston — usable as melodic percussion
- Twin-rotor ≈ 24-cylinder piston engine acoustically

### Turbine (Jet, 1–8 stages)
- Continuous broadband — no discrete firing events
- Blade-pass frequency dominates (tonal component)
- Compressor whine + combustion roar + turbine scream
- Best for sustained noise textures, risers, crashes

### Heat Engines (Stirling Alpha/Beta/Gamma, Thermoacoustic, Free-Piston)
- Quietest family — mechanical displacement, not combustion
- Rhythmic but soft — clicking, whooshing, resonant
- Thermoacoustic variant produces standing-wave tones
- Best for ghost notes, subtle textures, ambient percussion

## Target Audience

- Sound designers building custom drum kits for electronic/industrial music
- Film/game composers needing mechanical/engine ambiences and percussive hits
- Producers wanting physically-modeled drums that respond to performance
- Technical users who appreciate the engine metaphor as more than skin-deep

## Competitive Context

- **Heavyocity Damage**: cinematic percussion, sample-based — we are synthesis-based
- **Sonic Charge Microtonic**: elegant drum synth with 8 voices — closest architecture reference
- **AngeTheGreat engine-sim**: real-time engine audio simulation — closest sonic reference
- **Surge XT**: multi-oscillator synth — closest parameter architecture reference

## Non-Goals

- Not a realistic engine sound simulator (that's engine-sim)
- Not a sample player
- Not a general-purpose synthesizer
- No MIDI sequencer built-in (use DAW)
