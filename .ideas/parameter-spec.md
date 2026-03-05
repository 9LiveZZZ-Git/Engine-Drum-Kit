# Engine Drum Kit — Parameter Specification

## Parameter Naming Convention

All parameters use the pattern `pad{N}_{paramName}` where N = 0–15 (16 pads).
APVTS groups: one AudioProcessorParameterGroup per pad, plus a "Master" group.

## Per-Pad Parameters (× 16 pads)

### Core Voice
| ID | Name | Type | Range | Default | Unit |
|----|------|------|-------|---------|------|
| `pad{N}_engineType` | Engine Type | Choice | piston/rotary/turbine/stirling | piston | — |
| `pad{N}_strokeType` | Stroke Phase | Choice | intake/compression/power/exhaust | power | — |
| `pad{N}_tune` | Tune | Float | -24.0 to +24.0 | 0.0 | st |
| `pad{N}_fineTune` | Fine Tune | Float | -100.0 to +100.0 | 0.0 | ct |
| `pad{N}_level` | Level | Float | -inf to +6.0 | -6.0 | dB |
| `pad{N}_pan` | Pan | Float | -1.0 to +1.0 | 0.0 | — |
| `pad{N}_midiNote` | MIDI Note | Int | 0 to 127 | 36+N | — |
| `pad{N}_chokeGroup` | Choke Group | Int | 0 (none) to 8 | 0 | — |

### Amplitude Envelope
| ID | Name | Type | Range | Default | Unit |
|----|------|------|-------|---------|------|
| `pad{N}_attack` | Attack | Float | 0.0 to 500.0 | 0.5 | ms |
| `pad{N}_hold` | Hold | Float | 0.0 to 2000.0 | 10.0 | ms |
| `pad{N}_decay` | Decay | Float | 1.0 to 5000.0 | 200.0 | ms |
| `pad{N}_sustain` | Sustain | Float | 0.0 to 1.0 | 0.0 | — |
| `pad{N}_release` | Release | Float | 1.0 to 5000.0 | 100.0 | ms |

### Filter
| ID | Name | Type | Range | Default | Unit |
|----|------|------|-------|---------|------|
| `pad{N}_filterType` | Filter Type | Choice | off/lp/hp/bp/notch | lp | — |
| `pad{N}_filterCutoff` | Cutoff | Float | 20.0 to 20000.0 | 8000.0 | Hz |
| `pad{N}_filterReso` | Resonance | Float | 0.0 to 1.0 | 0.2 | — |
| `pad{N}_filterEnvAmt` | Env Amount | Float | -1.0 to +1.0 | 0.3 | — |
| `pad{N}_filterEnvDecay` | Env Decay | Float | 1.0 to 3000.0 | 150.0 | ms |

### Pitch Envelope
| ID | Name | Type | Range | Default | Unit |
|----|------|------|-------|---------|------|
| `pad{N}_pitchEnvAmt` | Pitch Env Amt | Float | -48.0 to +48.0 | 12.0 | st |
| `pad{N}_pitchEnvDecay` | Pitch Env Decay | Float | 1.0 to 1000.0 | 30.0 | ms |
| `pad{N}_pitchEnvCurve` | Pitch Curve | Float | -1.0 to +1.0 | -0.5 | — |

### Engine-Specific Slots (labels change per engine type)
| ID | Name | Type | Range | Default | Unit |
|----|------|------|-------|---------|------|
| `pad{N}_ep0` | Engine Param 0 | Float | 0.0 to 1.0 | 0.5 | — |
| `pad{N}_ep1` | Engine Param 1 | Float | 0.0 to 1.0 | 0.5 | — |
| `pad{N}_ep2` | Engine Param 2 | Float | 0.0 to 1.0 | 0.5 | — |
| `pad{N}_ep3` | Engine Param 3 | Float | 0.0 to 1.0 | 0.5 | — |
| `pad{N}_ep4` | Engine Param 4 | Float | 0.0 to 1.0 | 0.5 | — |
| `pad{N}_ep5` | Engine Param 5 | Float | 0.0 to 1.0 | 0.5 | — |

### Engine Param Label Map

**Piston engine:**
| Slot | Label | Mapping |
|------|-------|---------|
| ep0 | Bore | Cylinder diameter → base pitch |
| ep1 | Stroke | Piston travel → pitch sweep range |
| ep2 | Compression | Compression ratio → harmonic density |
| ep3 | RPM | Engine speed → firing rate / texture density |
| ep4 | Valve Timing | Valve overlap → noise character |
| ep5 | Cylinders | Cylinder count → voice layering |

**Rotary engine:**
| Slot | Label | Mapping |
|------|-------|---------|
| ep0 | Chamber Size | Epitrochoid scale → base pitch |
| ep1 | Eccentricity | Rotor orbit → modulation depth |
| ep2 | Seal Tightness | Apex seal condition → noise floor |
| ep3 | Port Timing | Port open/close → filter envelope |
| ep4 | Rotors | Rotor count (1–3) → density |
| ep5 | RPM | Speed → continuous tone pitch |

**Turbine engine:**
| Slot | Label | Mapping |
|------|-------|---------|
| ep0 | Spool | Blade-pass frequency → pitch |
| ep1 | Stages | Compressor/turbine stages → harmonic count |
| ep2 | Combustion | Fuel burn intensity → noise level |
| ep3 | Bypass | Bypass ratio → high-freq content |
| ep4 | Nozzle | Exhaust nozzle → filter shape |
| ep5 | Whine | Compressor whine level → tonal component |

**Stirling engine:**
| Slot | Label | Mapping |
|------|-------|---------|
| ep0 | Hot Temp | Temperature differential → energy/amplitude |
| ep1 | Cold Temp | Cold sink → decay character |
| ep2 | Displacement | Piston travel → excursion |
| ep3 | Regenerator | Regenerator efficiency → harmonic transfer |
| ep4 | Mechanism | Alpha/beta/gamma → topology |
| ep5 | Pressure | Mean pressure → density |

### Per-Pad Effects
| ID | Name | Type | Range | Default | Unit |
|----|------|------|-------|---------|------|
| `pad{N}_saturation` | Saturation | Float | 0.0 to 1.0 | 0.0 | — |
| `pad{N}_bitcrush` | Bit Crush | Float | 0.0 to 1.0 | 0.0 | — |
| `pad{N}_reverbSend` | Reverb Send | Float | 0.0 to 1.0 | 0.15 | — |
| `pad{N}_delaySend` | Delay Send | Float | 0.0 to 1.0 | 0.0 | — |

## Master Parameters

| ID | Name | Type | Range | Default | Unit |
|----|------|------|-------|---------|------|
| `master_level` | Master Level | Float | -inf to +6.0 | 0.0 | dB |
| `master_compThresh` | Comp Threshold | Float | -60.0 to 0.0 | -12.0 | dB |
| `master_compRatio` | Comp Ratio | Float | 1.0 to 20.0 | 4.0 | :1 |
| `master_compAttack` | Comp Attack | Float | 0.1 to 100.0 | 5.0 | ms |
| `master_compRelease` | Comp Release | Float | 10.0 to 1000.0 | 100.0 | ms |
| `master_reverbSize` | Reverb Size | Float | 0.0 to 1.0 | 0.3 | — |
| `master_reverbDamp` | Reverb Damp | Float | 0.0 to 1.0 | 0.5 | — |
| `master_reverbMix` | Reverb Mix | Float | 0.0 to 1.0 | 0.15 | — |
| `master_delayTime` | Delay Time | Float | 0.0 to 2000.0 | 250.0 | ms |
| `master_delayFeedback` | Delay Feedback | Float | 0.0 to 0.95 | 0.3 | — |
| `master_delayMix` | Delay Mix | Float | 0.0 to 1.0 | 0.0 | — |
| `master_limiterCeiling` | Limiter Ceil | Float | -6.0 to 0.0 | -0.3 | dB |
| `master_eqLow` | EQ Low | Float | -12.0 to +12.0 | 0.0 | dB |
| `master_eqMid` | EQ Mid | Float | -12.0 to +12.0 | 0.0 | dB |
| `master_eqHigh` | EQ High | Float | -12.0 to +12.0 | 0.0 | dB |

## Total Parameter Count

- Per pad: 30 parameters × 16 pads = 480
- Master: 15
- **Total: 495 parameters**
