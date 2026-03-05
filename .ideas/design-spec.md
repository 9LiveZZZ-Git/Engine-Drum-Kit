# Engine Drum Kit — Design Specification

## Visual Identity: Technical CAD / Engineering Blueprint

The UI presents as a precision instrument control panel — think oscilloscope meets CAD workstation.
No rounded playful shapes. No gradients. No skeuomorphic 3D bevels.
Everything is flat, measured, annotated, and precise.

## Color Palette

```
BACKGROUND
  bg-deep:        #08080F     (deepest — main canvas)
  bg-surface:     #12121E     (panel surfaces)
  bg-elevated:    #1A1A2E     (raised sections, active pad)
  bg-hover:       #222238     (hover states)
  
GRID & STRUCTURE
  grid-major:     #2A2A4A  @ 15% opacity   (major gridlines)
  grid-minor:     #2A2A4A  @  6% opacity   (minor gridlines)
  border:         #2A2A4A     (section borders)
  border-active:  #4A8FBF     (selected section)
  
TEXT
  text-primary:   #E2E8F0     (parameter names, values)
  text-secondary: #8890A4     (labels, units, annotations)
  text-dim:       #555566     (disabled, inactive)
  
ACCENT — STEEL BLUE (primary interactive)
  accent:         #4A8FBF     (active knobs, selected states, links)
  accent-bright:  #6BB3E0     (hover)
  accent-dim:     #2D5A7A     (track, inactive arc)
  
ACCENT — AMBER (engine activity / hot)
  hot:            #E8A838     (combustion, power stroke, clipping)
  hot-bright:     #FFD066     (peak activity)
  hot-dim:        #8A6420     (idle warm)
  
STROKE PHASE COLORS
  intake:         #4488CC     (cool blue — air)
  compression:    #CC8844     (warm amber — pressure building)
  power:          #EE4422     (red — combustion)
  exhaust:        #888888     (grey — spent gas)
  
ENGINE TYPE COLORS
  piston:         #4A8FBF     (steel blue)
  rotary:         #8B5CF6     (purple)
  turbine:        #10B981     (teal)
  stirling:       #F59E0B     (amber)
  
STATUS
  active:         #4ADE80     (green — voice playing)
  error:          #EF4444     (red)
  muted:          #555566     (grey)
```

## Typography

```
SECTION TITLES
  Font:     "DIN 2014", "Eurostile", system-ui
  Weight:   700
  Size:     11–13px
  Transform: uppercase
  Tracking: +2px
  Color:    text-secondary

PARAMETER NAMES
  Font:     "Inter", "Segoe UI", sans-serif
  Weight:   500
  Size:     9–10px
  Transform: uppercase
  Tracking: +1px
  Color:    text-secondary

PARAMETER VALUES / READOUTS
  Font:     "JetBrains Mono", "Inconsolata", monospace
  Weight:   600
  Size:     11–13px
  Variant:  tabular-nums
  Color:    text-primary

UNIT LABELS
  Font:     monospace
  Weight:   400
  Size:     7–8px
  Color:    text-dim

ANNOTATIONS / MEASUREMENTS
  Font:     "OCR B", monospace
  Weight:   400
  Size:     7px
  Color:    text-dim
```

## Grid System

- Major grid: every 80px, 1px lines at grid-major color
- Minor grid: every 20px, 1px lines at grid-minor color
- Grid visible on all panel backgrounds
- Optional: subtle dot grid variant (2px dots instead of lines)

## Blueprint UI Elements

### Dimension Lines
Thin 1px lines connecting a knob/control to its value readout.
Termination: small perpendicular tick marks (3–4px) at both ends.
Color: text-dim at 50% opacity. Value text centered on the line.

### Technical Callouts
Leader lines from components to annotation text.
Rules: 90° or 45° angles only. 1px steel-blue at 50% opacity.
3px solid dot at anchor point. Text in OCR/mono at 7px.

### Section Frames
Hairline border (1px border color). L-shaped corner marks extending 8px on each axis.
Section title breaks the top border, positioned 12px from left corner mark.
Interior: bg-surface with grid overlay.

### Knob Controls
- Outer arc track: 270° sweep, 2px stroke, accent-dim
- Value arc: variable length, 2px stroke, accent (or stroke-phase color)
- Pointer: 1px line from center, 70% of radius
- Fine tick marks: every 30° around outer edge, 1px, text-dim
- Value readout: centered below knob, monospace, tabular-nums
- Unit label: below value, 7px dim text
- NO 3D shading. NO drop shadows. NO glossy surfaces.

### Pad Grid (4×4)
Each pad: 60×60px square with 1px border.
Active pad: border-active color, bg-elevated fill.
Playing: brief accent flash on note-on, 100ms fade.
Pad label: centered, mono, showing MIDI note name + pad number.
Engine type indicator: 3px colored dot in top-right corner (using engine type color).

## Layout (1200 × 700px plugin window)

```
┌─────────────────────────────────────────────────────────────────┐
│  HEADER BAR (32px)                                              │
│  [Logo] ENGINE DRUM KIT    [Preset ◄ ►]    [CPU] [Settings]    │
├──────────────┬──────────────────────────────────────────────────┤
│              │                                                  │
│  PAD GRID    │  3D ENGINE VIEWPORT                             │
│  4×4         │  (Three.js WebGL — wireframe engine model)      │
│  260×260px   │  Responds to selected pad's engine type          │
│              │  Animates on note-on                             │
│              │  Wireframe + dimension annotations               │
│              │                                                  │
├──────────────┼──────────────────────────────────────────────────┤
│              │                                                  │
│  ENGINE      │  VOICE PARAMETERS                               │
│  SELECTOR    │  ┌─────────┬──────────┬──────────┬────────────┐ │
│              │  │ ENVELOPE │ FILTER   │ PITCH    │ ENGINE     │ │
│  ● Piston    │  │ A H D S R│ Type Cut │ Amt Dec  │ ep0..ep5   │ │
│  ○ Rotary    │  │         │ Res Env  │ Curve    │ (dynamic   │ │
│  ○ Turbine   │  │         │          │          │  labels)   │ │
│  ○ Stirling  │  └─────────┴──────────┴──────────┴────────────┘ │
│              │                                                  │
│  STROKE      ├──────────────────────────────────────────────────┤
│  ● Power     │  MASTER SECTION                                  │
│  ○ Exhaust   │  [Comp] [EQ Lo/Mid/Hi] [Reverb] [Delay] [Limit]│
│  ○ Intake    │  [Master Level ▬▬▬▬▬▬▬▬▬▬▬▬▬▬▬▬▬▬▬▬▬▬▬▬▬▬▬▬] │
│  ○ Compress  │  [Output Meter ████████░░░░░░░░░░░░░ -12dB]    │
│              │                                                  │
└──────────────┴──────────────────────────────────────────────────┘
```

## 3D Engine Viewport

Rendered via Three.js in the WebView. All models drawn as WIREFRAME LINE ART.

### Rendering Style
- `THREE.LineSegments` with `LineBasicMaterial` — no solid fills
- Line color: accent (steel blue) at 60% opacity
- Active/moving parts: accent-bright at 100%
- Dimension annotations: leader lines with measurement text (OCR font)
- Subtle bloom/glow on active stroke phase geometry (via EffectComposer + UnrealBloomPass)
- Background: bg-deep with grid overlay (CSS, not 3D)

### Per-Engine Models
- **Piston**: wireframe cylinders, pistons, crankshaft, con-rods. Pistons animate on note-on.
- **Rotary**: epitrochoid housing outline, triangular rotor, eccentric shaft. Rotor orbits on note-on.
- **Turbine**: nacelle outline, blade disc wireframes, center shaft. Blades spin on note-on.
- **Stirling**: cylinder outlines, pistons, transfer tube, regenerator. Pistons reciprocate.

### Animation
- On note-on: relevant geometry animates for ~500ms matching the amp envelope
- Stroke phase highlighted: the geometry corresponding to the current stroke phase glows brighter
- Idle state: slow ambient rotation (0.1 rad/s Y-axis), all geometry at dim opacity
- Camera: isometric-ish perspective, user can drag to orbit (OrbitControls)

## Interaction Model

- Click pad → selects it, updates all parameter displays and 3D viewport
- Knob drag → vertical drag changes value, shift+drag for fine control
- Double-click knob → reset to default
- Right-click knob → type exact value
- MIDI learn: ctrl+click knob, then move MIDI CC
- Preset browser: dropdown in header, arrow keys to browse
