# TODO — Audit & Refactor Nodi Creazione del Suono (Fasi 8, 9, 13)

> **Regola d'oro:** **NON modificare** i moduli già funzionanti e ben progettati:
> - **Strumenti:** `ins-bank-all`, `ins-cat-01..14` (`MiMOSoundBank` / SF2), `ins-felt-piano`, `ins-synth-va`, `ins-theremin-3d`, `ins-karplus-pluck`, `ins-drum-analog` + le 8 voci singole `drum-voice-*`.
> - **Effetti:** `fx-filtro-svf`, `fx-moog-ladder`, `fx-saturazione-soft`, `fx-chorus-bbd`, `fx-eco-nastro`, `fx-riverbero-fdn`, `fx-ms20-acid`, `fx-formant-vowel`, `fx-comb-resonator`, `fx-soap-phaser`, `fx-capacitor-tilt`.
> - **Buddy & Sequencer avanzati:** `buddy-bpm`, `buddy-steps`, `buddy-chord`, `buddy-math`, `buddy-invert`, `buddy-grids`, `buddy-marbles`, `buddy-stochas`, `buddy-parsimonious`, `util-circle-sequencer`, `util-drum-grid-sequencer`, `util-piano-roll`, `node-song-mixer`, `track-node`.

---

## 1. Doppioni & Sovrapposizioni da Pulire

- [ ] **1.1. Risolvere il doppione `util-clocked-master` vs `buddy-bpm` (Fase 8.5 vs 14.0)**
  - **Problema osservato:** esistono due Master Clock (`buddy-bpm` in *Buddy Companion* e `util-clocked-master` in *Sequencer & Ritmo*). Inoltre [`CanvasGraph.cpp`](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/GUI/CanvasGraph.cpp#L1046-L1060) assegna a `util-clocked-master` un ingresso `sync:bpm` invece di un'uscita `sync:bpm`, ed espone solo `bpm` e `swing` ignorando i 3 divisori `div1`, `div2`, `div3` presenti in [`MasterClockDirectorNode.h`](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/Audio/Modules/Utilities/MasterClockDirectorNode.h#L147-L161).
  - **Azione:** Tenere `buddy-bpm` come riferimento Master Tempo semplice e trasformare `util-clocked-master` in un vero **Clock Divider / Trigger Multiplier** (con ingresso `sync:bpm`, manopole `div1`, `div2`, `div3`, `swing` e 3 uscite `trigger:div1`, `trigger:div2`, `trigger:div3`) oppure nasconderlo dal catalogo se ridondante.

- [x] **1.2. Unificare/distinguere i 3 moduli Accordi (`util-chord-generator` vs `buddy-parsimonious` vs `buddy-chord`)**
  - **Problema osservato:** `buddy-chord` (controllo globale `sync:chord`), `buddy-parsimonious` (generatore armonico generativo) e `util-chord-generator` (Fase 8.4) si sovrappongono. In più `util-chord-generator` non ha `midi:in` in [`CanvasGraph.cpp`](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/GUI/CanvasGraph.cpp#L1022-L1045), quindi non può armonizzare le note singole in ingresso.
  - **Azione:** Dotare `util-chord-generator` di **`midi:in`** (per trasformare note singole di tastiera/arpeggiatore/microfono in accordi) e renderlo chiaramente un **MIDI Harmonizer / Chord Voicer**, distinto da `buddy-parsimonious` (generativo autonomo) e `buddy-chord` (controller `sync:chord`).

- [x] **1.3. Chiarire `ins-daisy-drum` vs `ins-drum-analog` (Fase 13.1)**
  - **Problema osservato:** [`CanvasGraph.cpp`](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/GUI/CanvasGraph.cpp#L1075-L1083) tratta `ins-daisy-drum` come un kit a 5 trigger (`kick`, `snare`, `clap`, `hat`, `tom`), ma [`DaisyDrumVoice.h`](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/Audio/Modules/Instruments/DaisyDrumVoice.h#L143-L176) sintetizza solo 4 voci (Kick808, Snare, HiHat, PunchKick) ed espone **solo 3 manopole** (`vol`, `pitch`, `decay`) lasciando nascosto il parametro `punch`/`snappy`/`drive` già implementato nel DSP.
  - **Azione:** Esporre la 4ª manopola **`punch` ("Punch / Snappy")** su `ins-daisy-drum` e mappare in modo pulito anche `clap` / `tom` (o etichettare chiaramente i pin supportati).

- [ ] **1.4. Allineare `ROADMAP_TODO.md` (Fase 13.1 `ReverbSC` fantasma)**
  - **Problema osservato:** La Fase 13.1 di [`ROADMAP_TODO.md`](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/ROADMAP_TODO.md#L318) segna `[x]` *Studio ReverbSC* (`[Spazio]`, `[Colore]`, `[Mix]`), ma il modulo non esiste né in [`PresetCatalog.cpp`](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/GUI/PresetCatalog.cpp) né in `Source/Audio/Modules/` (esiste solo `fx-riverbero-fdn`).
  - **Azione:** Decidere se implementare davvero `fx-reverb-sc` basato su `daisysp::ReverbSc` (solo se aggiunge valore rispetto a `fx-riverbero-fdn`) oppure togliere il doppione dalla roadmap.

---

## 2. Categorie & Etichette Motore da Sistemare (`PresetCatalog.cpp`)

- [x] **2.1. Correggere il campo `engine` su tutti i nodi C++ / DaisySP / Bespoke**
  - **Problema osservato:** In [`PresetCatalog.cpp`](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/GUI/PresetCatalog.cpp#L257-L271) e [`PresetCatalog.cpp`](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/GUI/PresetCatalog.cpp#L379), `fx-bitcrush`, `ut-looper-tape`, `util-step-sequencer`, `util-arpeggiator`, `util-chord-generator`, `ut-scale-lock`, `mod-lfo-poly`, `mod-env-follower` sono etichettati `"Faust"` anche se in [`AudioEngine.h`](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/Audio/AudioEngine.h#L2752-L2824) usano classi C++ native (`BitcrushNode`, `TapeLooperProcessor`, `StepSequencerNode`, ecc.).
  - **Azione:** Aggiornare l'etichetta `engine` a `"DSP"` / `"Bespoke"` / `"DaisySP"` in modo coerente con l'effettivo motore DSP.

- [ ] **2.2. Ricollocare `ut-looper-tape` & `fx-shuffler` / `fx-autotune` nelle categorie giuste**
  - **Problema osservato:** `ut-looper-tape` è in `utilityCatalog` (*Looper & Performance*) pur essendo un processore audio in tempo reale (`audio:in` -> `audio:out`), mentre `fx-shuffler` (beat repeat / glitch) è in `effectCatalog` senza pin `sync:bpm`.
  - **Azione:**
    - Aggiungere il pin **`sync:bpm`** a `fx-shuffler` (e in generale agli effetti tempo-dipendenti come `fx-eco-nastro`) in [`CanvasGraph.cpp`](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/GUI/CanvasGraph.cpp).
    - Valutare lo spostamento/duplicazione visiva di `ut-looper-tape` in una sottocartella dedicata chiara (*Looper & Performance Audio*).

---

## 3. Manopole, Pin e Funzionalità Rotte / Incomplete

- [x] **3.1. `ut-looper-tape` (Fase 8.1) — Esporre tutti i parametri del registratore**
  - **Stato attuale:** [`CanvasGraph.cpp`](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/GUI/CanvasGraph.cpp#L1807-L1814) espone solo `vol` e `feedback`, mentre [`TapeLooperProcessor.h`](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/Audio/Modules/Utilities/TapeLooperProcessor.h#L160-L177) supporta `mix`, `bpm`, `rev` (Reverse), `half` (Half-Speed 1/2x) e `state`.
  - **Azione:** Esporre `mix` (Dry/Wet) come manopola modulabile accanto a `vol` e `feedback`, e verificare che i pulsanti tattili sulla card (`REC`, `PLAY`, `OVERDUB`, `REV`, `1/2X`, `STOP`) comunichino sempre con `TapeLooperProcessor::setParameter`.

- [x] **3.2. `util-step-sequencer` (Fase 8.2) — Pin `cv:pitch` + Manopola `steps`**
  - **Stato attuale:** [`CanvasGraph.cpp`](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/GUI/CanvasGraph.cpp#L1815-L1823) ha solo `bpm`, `swing`, `gate` (manca `steps` 8/16 pur gestito in [`SequencerUnits.h`](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/Audio/Modules/Utilities/SequencerUnits.h#L130)), e in uscita espone `mod:out` generico invece di `cv:pitch` + `mod:gate` come i sequencer più recenti.
  - **Azione:** Esporre `steps` (o selettore 8/16 sincronizzabile con `sync:steps`) e standardizzare le uscite (`midi:out`, `trigger:out`, `cv:pitch`).

- [x] **3.3. `ut-scale-lock` (Fase 13.3) — Aggiungere `midi:in` e `midi:out`**
  - **Stato attuale:** [`CanvasGraph.cpp`](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/GUI/CanvasGraph.cpp#L857-L868) espone solo `mod:in` / `mod:out` (CV), quindi non può quantizzare flussi MIDI da Tastiera/Sequencer/Buddy.
  - **Azione:** Aggiungere **`midi:in`** e **`midi:out`** con quantizzazione reale delle note MIDI alla scala/tonica selezionata (`ScaleLock`).

- [ ] **3.4. `fx-autotune` & `fx-shuffler` (Fase 13.3) — Verifica DSP & Scaling Parametri**
  - **Stato attuale:** Verificare che in [`AutotunePitchNode.h`](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/Audio/Modules/Effects/AutotunePitchNode.h#L44-L64) e [`BufferShufflerNode.h`](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/Audio/Modules/Effects/BufferShufflerNode.h#L45-L68) il passaggio valori da manopola (`0..1` normalizzato) corrisponda alle unità visualizzate (`%`, `x`, `Scala 0..5`) e che `fx-shuffler` riceva il BPM dal `sync:bpm` o dal `Buddy Master BPM`.

- [ ] **3.5. Sub-Canvas & Palette Micro-DSP (Fase 9.1–9.2) — Da visivo a DSP reale**
  - **Stato attuale:** [`getMicroDspPaletteBlocks()`](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Source/GUI/PresetCatalog.cpp#L661-L684) contiene solo 7 blocchi (`pal-osc`, `pal-noise`, `pal-svf`, `pal-env`, `pal-sat`, `pal-dly`, `pal-lfo`), e l'aggiunta di nuovi blocchi `pal-*` dentro il Sub-Canvas non modifica il grafo DSP reale in `AudioEngine.h` (che istanzia solo il processore monolitico del nodo padre).
  - **Azione:**
    1. Completare i blocchi Micro-DSP mancanti (`Moog Ladder`, `Soft Clipper/VCA`, `Sommatore CV`, `S&H`) o rimuovere dall'UI quelli non ancora collegati al DSP reale.
    2. Implementare un **Sub-Graph DSP modulare** (o mappatura effettiva dei parametri `b0..bN`) così che aggiungere/collegare un blocco Micro-DSP nel Sub-Canvas produca davvero suono/filtraggio/modulazione udibile.

---

## Ordine Consigliato di Esecuzione (Senza Toccare i Nodi Sani)
1. **Pulizia rapida Catalogo & Categorie (`2.1`, `2.2`, `1.4`)** — zero rischi sui nodi esistenti.
2. **Fix Manopole & Pin mancanti (`1.3`, `3.1`, `3.2`, `3.3`, `3.4`)** — rende subito utilizzabili `ins-daisy-drum`, `ut-looper-tape`, `util-step-sequencer`, `util-chord-generator`, `ut-scale-lock`, `fx-shuffler`.
3. **Consolidamento Clock & Accordi (`1.1`, `1.2`)** — elimina i doppioni ambigui in sidebar.
4. **Upgrade Sub-Canvas Micro-DSP (`3.5`)** — intervento più profondo dedicato alla Fase 9.
