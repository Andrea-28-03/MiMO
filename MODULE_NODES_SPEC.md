# Specifica Reale Moduli, Controlli & Nodi (MiMO Hub)
> Generato direttamente dal codice C++ attivo (`CanvasGraph.cpp` + `PresetCatalog.cpp`) per confrontare 1:1 programma e sito (`mimo_module_designer.html`).
> Vedi anche: [Architecture/12_NODI_PIN_E_CONNESSIONI.md](Architecture/12_NODI_PIN_E_CONNESSIONI.md).

## 1. Legenda Forme & Colori Pin Ufficiali

| Forma (`PinShapeType`) | Segnale | Colore Canonico | Regola |
|---|---|---|---|
| `AudioCircle` (Cerchio) | `audio:*` | `fountainInk` / Nero | Solo audio stereo <-> audio |
| `MidiPentagon` (Pentagono) | `midi:out` / `midi:in` | `crayonLilac` (Lilla) | Solo note MIDI <-> `midi:in` |
| `TriggerDiamond` (Rombo) | `trigger:*` | `0xFFFF7A18` (Arancio) | Solo impulsi Trigger <-> Trigger |
| `ModulationTri` (Triangolo) | `mod:*` / `cv:*` / `param:*` | Pastello (OUT) / Grigio (IN) | Solo CV continuo <-> manopole o `mod:in` |
| `SyncSquare` (Quadrato) | `sync:bpm` / `steps` / `chord` | Ocra / Lilla / Verde | Solo stesso sottotipo Sync |
| `HardwareLink` (Cerchio/Link) | `inst:out` -> `inst:in` | `crayonCherry` (Ciliegia) | Lega timbro Strumento al Modulo HW |

## 2. Nodi & Pin Estratti da `CanvasGraph.cpp`

### `node.type == NodeType::RockPiCentral`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"audio:p" + juce::String(i + 1)` | **IN** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `cx, node.pos.y + node.size.y + 4.0f` |
| `"audio:out"` | **OUT** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x + node.size.x + 4.0f, node.pos.y + node.size.y * 0.52f` |

### `node.id == "hw-drum"`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"audio:out"` | **OUT** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x + 29.0f, node.pos.y` |
| `"trigger:piezo" + juce::String(i + 1)` | **OUT** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x + node.size.x, py + 13.0f` |
| `"mod:piezo_vel_" + juce::String(i + 1)` | **OUT** | `ModulationTri` | `MiMOLookAndFeel::crayonCherry` | `node.pos.x + node.size.x, py + 11.0f` |
| `"audio:piezo_raw_" + juce::String(i + 1)` | **OUT** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x + node.size.x, py + 11.0f` |
| `"trigger:piezo" + juce::String(p + 1)` | **OUT** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x + node.size.x, node.pos.y + 85.0f + static_cast<float>(p) * 30.0f` |
| `"mod:vel"` | **OUT** | `ModulationTri` | `MiMOLookAndFeel::crayonCherry` | `node.pos.x + node.size.x, node.pos.y + 85.0f + 5.0f * 30.0f + 14.0f` |
| `"mod:" + m.key` | **OUT** | `ModulationTri` | `m.colour` | `node.pos.x + node.size.x, my` |
| `"mod:" + m.key` | **OUT** | `ModulationTri` | `m.colour` | `node.pos.x + node.size.x, my` |

### `node.id.startsWith("hw-midi-keyboard")`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"audio:out"` | **OUT** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x + node.size.x, node.pos.y + 38.0f` |
| `"midi:out"` | **OUT** | `MidiPentagon` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x + node.size.x, node.pos.y + 64.0f` |
| `"trigger:out"` | **OUT** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x + node.size.x, node.pos.y + 90.0f` |
| `"cv:pitch"` | **OUT** | `ModulationTri` | `MiMOLookAndFeel::crayonCyan` | `node.pos.x + node.size.x, node.pos.y + 116.0f` |
| `"mod:gate"` | **OUT** | `ModulationTri` | `MiMOLookAndFeel::crayonSage` | `node.pos.x + node.size.x, node.pos.y + 142.0f` |
| `"mod:vel"` | **OUT** | `ModulationTri` | `MiMOLookAndFeel::crayonCherry` | `node.pos.x + node.size.x, node.pos.y + 168.0f` |

### `node.id.startsWith("hw-midi-controller")`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"mod:cc" + juce::String(i + 1)` | **OUT** | `ModulationTri` | `MiMOLookAndFeel::crayonPeach` | `node.pos.x + node.size.x, node.pos.y + 59.0f + static_cast<float>(i) * 26.0f` |

### `node.id.startsWith("node-submaster")`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"audio:in"` | **IN** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x, node.pos.y + node.size.y * 0.5f` |
| `"audio:out"` | **OUT** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x + node.size.x, node.pos.y + node.size.y * 0.5f` |
| `"audio:out"` | **OUT** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x + 29.0f, node.pos.y` |
| `"inst:out"` | **OUT** | `AudioCircle` | `MiMOLookAndFeel::crayonCherry` | `node.pos.x + node.size.x, node.pos.y + 17.0f` |

### `node.id.startsWithIgnoreCase("track-node")`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"trigger:in"` | **IN** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x, node.pos.y + 28.0f` |
| `"sync:bpm"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonOchre` | `node.pos.x, node.pos.y + 56.0f` |
| `"sync:steps"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x, node.pos.y + 84.0f` |
| `"trigger:out"` | **OUT** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x + node.size.x, node.pos.y + 44.0f` |
| `"mod:out"` | **OUT** | `ModulationTri` | `MiMOLookAndFeel::crayonCyan` | `node.pos.x + node.size.x, node.pos.y + 72.0f` |
| `"inst:dx"` | **OUT** | `AudioCircle` | `MiMOLookAndFeel::crayonCherry` | `node.pos.x + node.size.x, topHeaderCentreY` |
| `"inst:sx"` | **OUT** | `AudioCircle` | `MiMOLookAndFeel::crayonCherry` | `node.pos.x + node.size.x, topHeaderCentreY` |

### `node.id == "hw-mic" || node.isIntegratedMic`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"trigger:out"` | **OUT** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x + node.size.x, node.pos.y + 108.0f` |
| `"mod:" + m.key` | **OUT** | `ModulationTri` | `m.colour` | `node.pos.x + node.size.x, my` |

### `node.type == NodeType::NestedEffect`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"audio:in"` | **IN** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x + 29.0f, node.pos.y + node.size.y` |
| `"audio:out"` | **OUT** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x + 29.0f, node.pos.y` |
| `"audio:in"` | **IN** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x, node.pos.y + 32.0f` |
| `"audio:out"` | **OUT** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x + node.size.x, node.pos.y + 32.0f` |

### `hasBpm) { pins.push_back({ node.id, "sync:bpm", false, false, MiMOLookAndFeel::crayonOchre, { node.pos.x, node.pos.y + 60.0f }, { -1.0f, 0.0f }, MiMOLookAndFeel::PinShapeType::SyncSquare }`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"sync:bpm"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonOchre` | `node.pos.x, node.pos.y + 60.0f` |

### `CanvasGraphHelper::isVst3NodeId(node.id)`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"midi:in"` | **IN** | `MidiPentagon` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x, node.pos.y + 64.0f` |

### `isBuddyBpm`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"sync:bpm"` | **OUT** | `SyncSquare` | `MiMOLookAndFeel::crayonOchre` | `node.pos.x + node.size.x, node.pos.y + 70.0f` |
| `"trigger:clock"` | **OUT** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x + node.size.x, node.pos.y + 118.0f` |

### `isBuddySteps`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"sync:steps"` | **OUT** | `SyncSquare` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x + node.size.x, node.pos.y + 70.0f` |

### `isBuddyChord`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"sync:chord"` | **OUT** | `SyncSquare` | `chordGreen` | `node.pos.x + node.size.x, node.pos.y + 70.0f` |

### `isBuddyMath`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"mod:a"` | **IN** | `ModulationTri` | `MiMOLookAndFeel::crayonCyan` | `node.pos.x, node.pos.y + 60.0f` |
| `"mod:b"` | **IN** | `ModulationTri` | `MiMOLookAndFeel::crayonSage` | `node.pos.x, node.pos.y + 110.0f` |
| `"mod:out"` | **OUT** | `ModulationTri` | `MiMOLookAndFeel::crayonCyan` | `node.pos.x + node.size.x, node.pos.y + 70.0f` |

### `isBuddyInvert`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"mod:in"` | **IN** | `ModulationTri` | `MiMOLookAndFeel::crayonPeach` | `node.pos.x, node.pos.y + 70.0f` |
| `"mod:out"` | **OUT** | `ModulationTri` | `MiMOLookAndFeel::crayonPeach` | `node.pos.x + node.size.x, node.pos.y + 70.0f` |
| `"trigger:in"` | **IN** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x, node.pos.y + 28.0f` |
| `"sync:bpm"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonOchre` | `node.pos.x, node.pos.y + 56.0f` |
| `"sync:steps"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x, node.pos.y + 84.0f` |
| `"sync:chord"` | **IN** | `SyncSquare` | `chordGreen` | `node.pos.x, node.pos.y + 112.0f` |
| `"audio:out"` | **OUT** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x + node.size.x, node.pos.y + 24.0f` |
| `"trigger:kick"` | **OUT** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x + node.size.x, node.pos.y + 54.0f` |
| `"trigger:snare"` | **OUT** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x + node.size.x, node.pos.y + 84.0f` |
| `"trigger:hat"` | **OUT** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x + node.size.x, node.pos.y + 114.0f` |
| `"mod:accent"` | **OUT** | `ModulationTri` | `MiMOLookAndFeel::crayonCyan` | `node.pos.x + node.size.x, node.pos.y + 144.0f` |
| `"trigger:in"` | **IN** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x, node.pos.y + 28.0f` |
| `"sync:bpm"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonOchre` | `node.pos.x, node.pos.y + 56.0f` |
| `"sync:steps"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x, node.pos.y + 84.0f` |
| `"sync:chord"` | **IN** | `SyncSquare` | `chordGreen` | `node.pos.x, node.pos.y + 112.0f` |
| `"audio:out"` | **OUT** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x + node.size.x, node.pos.y + 24.0f` |
| `"midi:out"` | **OUT** | `MidiPentagon` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x + node.size.x, node.pos.y + 54.0f` |
| `"trigger:out"` | **OUT** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x + node.size.x, node.pos.y + 84.0f` |
| `"cv:pitch"` | **OUT** | `ModulationTri` | `MiMOLookAndFeel::crayonCyan` | `node.pos.x + node.size.x, node.pos.y + 114.0f` |
| `"mod:gate"` | **OUT** | `ModulationTri` | `MiMOLookAndFeel::crayonSage` | `node.pos.x + node.size.x, node.pos.y + 144.0f` |
| `"sync:bpm"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonOchre` | `node.pos.x, node.pos.y + 56.0f` |
| `"sync:steps"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x, node.pos.y + 84.0f` |
| `"sync:chord"` | **IN** | `SyncSquare` | `chordGreen` | `node.pos.x, node.pos.y + 112.0f` |
| `"trigger:in"` | **IN** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x, node.pos.y + 28.0f` |
| `"audio:out"` | **OUT** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x + node.size.x, node.pos.y + 24.0f` |
| `"midi:out"` | **OUT** | `MidiPentagon` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x + node.size.x, node.pos.y + 54.0f` |
| `"trigger:out"` | **OUT** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x + node.size.x, node.pos.y + 84.0f` |
| `"mod:chord"` | **OUT** | `ModulationTri` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x + node.size.x, node.pos.y + 114.0f` |

### `isScale`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"mod:in"` | **IN** | `ModulationTri` | `MiMOLookAndFeel::crayonMint` | `node.pos.x, node.pos.y + 32.0f` |
| `"midi:in"` | **IN** | `MidiPentagon` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x, node.pos.y + 62.0f` |
| `"sync:chord"` | **IN** | `SyncSquare` | `chordGreen` | `node.pos.x, node.pos.y + 92.0f` |
| `"mod:out"` | **OUT** | `ModulationTri` | `MiMOLookAndFeel::crayonMint` | `node.pos.x + node.size.x, node.pos.y + 32.0f` |
| `"midi:out"` | **OUT** | `MidiPentagon` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x + node.size.x, node.pos.y + 62.0f` |
| `"audio:in"` | **IN** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x, node.pos.y + 28.0f` |
| `"mod:out"` | **OUT** | `ModulationTri` | `MiMOLookAndFeel::crayonOchre` | `node.pos.x + node.size.x, node.pos.y + 36.0f` |

### `isLooper`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"sync:bpm"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonOchre` | `node.pos.x, node.pos.y + 88.0f` |
| `"audio:in"` | **IN** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x, node.pos.y + 28.0f` |
| `"trigger:in"` | **IN** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x, node.pos.y + 58.0f` |
| `"audio:out"` | **OUT** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x + node.size.x, node.pos.y + 28.0f` |
| `"sync:bpm"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonOchre` | `node.pos.x, node.pos.y + 56.0f` |
| `"sync:steps"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x, node.pos.y + 84.0f` |
| `"trigger:in"` | **IN** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x, node.pos.y + 28.0f` |
| `"trigger:ring" + juce::String(r + 1)` | **OUT** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x + node.size.x, py` |
| `"sync:bpm"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonOchre` | `node.pos.x, node.pos.y + 56.0f` |
| `"sync:steps"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x, node.pos.y + 84.0f` |
| `"trigger:in"` | **IN** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x, node.pos.y + 28.0f` |
| `trkPinIds[t]` | **OUT** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x + node.size.x, node.pos.y + 60.0f + static_cast<float>(t) * 29.0f` |
| `"midi:in"` | **IN** | `MidiPentagon` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x, node.pos.y + 32.0f` |
| `"trigger:in"` | **IN** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x, node.pos.y + 62.0f` |
| `"trigger:reset"` | **IN** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x, node.pos.y + 92.0f` |
| `"sync:bpm"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonOchre` | `node.pos.x, node.pos.y + 122.0f` |
| `"midi:out"` | **OUT** | `MidiPentagon` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x + node.size.x, node.pos.y + 32.0f` |
| `"trigger:out"` | **OUT** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x + node.size.x, node.pos.y + 62.0f` |
| `"trigger:accent"` | **OUT** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x + node.size.x, node.pos.y + 92.0f` |
| `"mod:out"` | **OUT** | `ModulationTri` | `MiMOLookAndFeel::crayonMint.darker(0.30f)` | `node.pos.x + node.size.x, node.pos.y + 122.0f` |

### `isPianoRoll`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"sync:bpm"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonOchre` | `node.pos.x, node.pos.y + 56.0f` |
| `"sync:steps"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x, node.pos.y + 84.0f` |
| `"sync:chord"` | **IN** | `SyncSquare` | `chordGreen` | `node.pos.x, node.pos.y + 112.0f` |
| `"trigger:in"` | **IN** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x, node.pos.y + 28.0f` |
| `"midi:out"` | **OUT** | `MidiPentagon` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x + node.size.x, node.pos.y + 34.0f` |
| `"trigger:out"` | **OUT** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x + node.size.x, node.pos.y + 68.0f` |
| `"cv:pitch"` | **OUT** | `ModulationTri` | `MiMOLookAndFeel::crayonCyan` | `node.pos.x + node.size.x, node.pos.y + 102.0f` |
| `"mod:gate"` | **OUT** | `ModulationTri` | `MiMOLookAndFeel::crayonSage` | `node.pos.x + node.size.x, node.pos.y + 136.0f` |

### `isArp`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"midi:in"` | **IN** | `MidiPentagon` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x, ly` |
| `"trigger:in"` | **IN** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x, ly` |
| `"sync:bpm"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonOchre` | `node.pos.x, ly` |
| `"sync:steps"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x, ly` |
| `"sync:chord"` | **IN** | `SyncSquare` | `chordGreen` | `node.pos.x, ly` |
| `"midi:out"` | **OUT** | `MidiPentagon` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x + node.size.x, node.pos.y + 28.0f` |
| `"trigger:out"` | **OUT** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x + node.size.x, node.pos.y + 58.0f` |
| `isSeq ? "cv:pitch" : "mod:out"` | **OUT** | `ModulationTri` | `node.crayonColour` | `node.pos.x + node.size.x, node.pos.y + 88.0f` |

### `isChord`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"midi:in"` | **IN** | `MidiPentagon` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x, node.pos.y + 28.0f` |
| `"trigger:in"` | **IN** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x, node.pos.y + 56.0f` |
| `"sync:bpm"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonOchre` | `node.pos.x, node.pos.y + 84.0f` |
| `"sync:steps"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x, node.pos.y + 112.0f` |
| `"sync:chord"` | **IN** | `SyncSquare` | `chordGreen` | `node.pos.x, node.pos.y + 140.0f` |
| `"audio:out"` | **OUT** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x + node.size.x, node.pos.y + 24.0f` |
| `"midi:out"` | **OUT** | `MidiPentagon` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x + node.size.x, node.pos.y + 54.0f` |
| `"mod:out"` | **OUT** | `ModulationTri` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x + node.size.x, node.pos.y + 84.0f` |

### `isClock`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"sync:bpm"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonOchre` | `node.pos.x, node.pos.y + 56.0f` |
| `"trigger:in"` | **IN** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x, node.pos.y + 28.0f` |
| `"trigger:out"` | **OUT** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x + node.size.x, node.pos.y + 28.0f` |
| `"mod:out"` | **OUT** | `ModulationTri` | `MiMOLookAndFeel::crayonSage` | `node.pos.x + node.size.x, node.pos.y + 58.0f` |
| `"sync:bpm"` | **IN** | `SyncSquare` | `MiMOLookAndFeel::crayonOchre` | `node.pos.x, node.pos.y + 28.0f` |
| `"mod:out"` | **OUT** | `ModulationTri` | `juce::Colour(0xFFFF9840)` | `node.pos.x + node.size.x, node.pos.y + 38.0f` |
| `"trigger:out"` | **OUT** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x + node.size.x, node.pos.y + 72.0f` |

### `isFullDrumKit`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"inst:in"` | **IN** | `AudioCircle` | `MiMOLookAndFeel::crayonCherry` | `node.pos.x, node.pos.y + 18.0f` |
| `drumPinIds[d]` | **IN** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x, node.pos.y + 42.0f + static_cast<float>(d) * 24.0f` |
| `"midi:in"` | **IN** | `MidiPentagon` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x, node.pos.y + 166.0f` |
| `"audio:out"` | **OUT** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x + node.size.x, node.pos.y + 24.0f` |
| `"inst:in"` | **IN** | `AudioCircle` | `MiMOLookAndFeel::crayonCherry` | `node.pos.x, node.pos.y + 24.0f` |
| `"trigger:in"` | **IN** | `TriggerDiamond` | `juce::Colour(0xFFFF7A18)` | `node.pos.x, node.pos.y + 52.0f` |
| `"midi:in"` | **IN** | `MidiPentagon` | `MiMOLookAndFeel::crayonLilac` | `node.pos.x, node.pos.y + 80.0f` |
| `"audio:out"` | **OUT** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x + node.size.x, node.pos.y + 24.0f` |

### `node.type == NodeType::SongMixer`

| Pin ID | Dir | Forma | Colore | Posizione (`CanvasGraph.cpp`) |
|---|---|---|---|---|
| `"audio:mimo"` | **IN** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x, node.pos.y + 80.0f` |
| `pinId` | **IN** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `cx + chW * 0.5f, node.pos.y + node.size.y` |
| `"audio:out"` | **OUT** | `AudioCircle` | `MiMOLookAndFeel::fountainInk` | `node.pos.x + node.size.x, node.pos.y + node.size.y * 0.5f` |

