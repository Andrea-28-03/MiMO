# MiMO Hub — Roadmap Operativa & Taskboard delle Funzionalità (V3 -> V4)

> **Tracker Ufficiale di Avanzamento, Routing Architetturale & Sound Design**
>
> 🏛️ **Costituzione Architetturale & UX (V4):** [12_MIMO_V4_MASTER_VISION.md](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/Architecture/12_MIMO_V4_MASTER_VISION.md)
> 🧭 **Master Router & Regole Globali:** [00_MIMO_MASTER.md](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/Architecture/00_MIMO_MASTER.md)
> 🔌 **Specifica Nodi, Pin & Compatibilità:** [12_NODI_PIN_E_CONNESSIONI.md](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/Architecture/12_NODI_PIN_E_CONNESSIONI.md)
> 🎞️ **Specifica Tab `TIMELINE` & *Ghost Hands*:** [13_TIMELINE_AND_GHOST_HANDS_SPEC.md](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/Architecture/13_TIMELINE_AND_GHOST_HANDS_SPEC.md)
> 🎚️ **Linee Guida `SongMixer` × `TIMELINE` DAW:** [14_TIMELINE_MIXER_DAW_GUIDELINES.md](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/Architecture/14_TIMELINE_MIXER_DAW_GUIDELINES.md)
> 📜 **Crediti & Licenze Open Source:** [THIRD_PARTY_CREDITS.md](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/THIRD_PARTY_CREDITS.md)
> 📖 **Documento Tecnico di Riferimento:** [01_CATALOGO_MODULI_DSP.md](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/_DSP_REFERENCES/01_CATALOGO_MODULI_DSP.md)
> Tutti i moduli, algoritmi di sintesi, voci percussive, blocchi di controllo e componenti micro-DSP fanno riferimento alle specifiche matematiche e bibliografiche del catalogo ufficiale.
>
> 🤖 **Sistema di Auto-Routing Agenti Autonomo:**
> **Non è necessario taggare manualmente gli agenti nel prompt.** L'assistente analizza il contesto operativo di ciascun task e attiva autonomamente il dominio di competenza e gli standard architetturali corrispondenti:
> - `[@HUB]`: Orchestratore GUI JUCE, layout, coordinate spazio mondo, canvas, gerarchia e rendering flat pastello.
> - `[@AUDIO]`: DSP real-time a 60 FPS, algoritmi di sintesi (ZDF/TPT, PolyBLEP, Waveguides), zero allocazioni (`new`, `push_back`) e lock-free nel callback audio.
> - `[@LOGIC]`: Macchine a stati, gestione scene, routing eventi, sequencer a passi e transizioni deterministiche.
> - `[@HARDWARE]`: Integrazione sensori fisici (Piezo Drum P1, Camera 3D Eye, Microfono ADC).
> - `[@COMMS]`: Protocolli seriali, I2C MiMO Link, MediaPipe JSON, IPC.
> - `[@STANDARDS]`: Regola anti-monolite (< 1000 righe per file), 4 Pilastri, standard di codice C++20.
> - `[@DATA]`: Preset catalog, gestione formati JSON, serializzazione snapshot e polaroid.
> - `[@DEVOPS]`: CMake, compilazione MSVC, integrità della build e packaging Rock Pi.

---

## 🏛️ Fase 0: Decomposizione Modulare di MainComponent (Regola Anti-Monolite)
*Completata con successo: `MainComponent.cpp` ridotto da 8.945 a 788 righe secondo i 4 Pilastri architetturali.*

- [x] **0.1. Scorporo di `CanvasRenderer` (`Source/GUI/CanvasRenderer.h / .cpp`)** `[@HUB @STANDARDS]`
- [x] **0.2. Scorporo di `SidebarComponent` (`Source/GUI/SidebarComponent.h / .cpp`)** `[@HUB @STANDARDS]`
- [x] **0.3. Scorporo di `BottomDock` & `SceneBar` (`Source/GUI/BottomDock.h / .cpp`)** `[@HUB @LOGIC @STANDARDS]`
- [x] **0.4. Riduzione di `MainComponent` a Coordinatore Lean (< 800 righe)** `[@HUB @STANDARDS @DEVOPS]`

---

## 📋 Fase 1: Workflow & Interazione Canvas Core (UX Fondamentale)
*Navigazione base, selezione lasso, undo/redo e occlusione schede.*

- [x] **1.1. Selezione Multipla (Lasso / Marquee Selection)** `[@HUB @STANDARDS]`
- [x] **1.2. Copia & Incolla (CTRL+C / CTRL+V)** `[@HUB @DATA]`
- [x] **1.3. Sistema Undo / Redo (CTRL+Z / CTRL+SHIFT+Z)** `[@HUB @DATA @LOGIC]`
- [x] **1.4. Zoom Diretto con Rotella del Mouse Fisico** `[@HUB]`
- [x] **1.5. Cursore a Manina su Spazio Vuoto del Canvas** `[@HUB]`
- [x] **1.6. Occlusione Grafica Perfetta (Z-Index Opaque Cards)** `[@HUB @STANDARDS]`

---

## 🎨 Fase 2: Interfaccia, Menu Rapidi e Nomenclatura Professionale
*Menu rapidi, shortcut modali e nomenclatura audio di alta qualità.*

- [x] **2.1. Quick-Add Menu con `Shift + A`** `[@HUB @DATA]`
- [x] **2.2. Sezione "Scorciatoie" nelle Impostazioni** `[@HUB @DATA]`
- [x] **2.3. Eliminazione Conflitti Grafici & Accesso Sub-Canvas (Doppio Click / TAB)** `[@HUB @LOGIC @AUDIO]`
- [x] **2.4. Correzione Caratteri e Codifica UTF-8** `[@HUB @DEVOPS]`
- [x] **2.5. Nomenclatura Professionale della Libreria** `[@HUB @AUDIO]`

---

## ⚡ Fase 3: Smart Routing & Gestione Spaziale Cavi nel Canvas
*Auto-insert effetti su cavo, ripple delete e cavi timbrici.*

- [x] **3.1. Auto-Drop Effetto su Cavo (Insert in Serie Automatico)** `[@HUB @AUDIO]`
- [x] **3.2. Auto-Compattazione alla Rimozione (Ripple Delete)** `[@HUB @AUDIO]`
- [x] **3.3. Cavi Dinamici con Colore Timbrico dell'Effetto** `[@HUB @AUDIO]`
- [x] **3.4. Auto-Collegamento Diretto da Libreria** `[@HUB @AUDIO]`
- [x] **3.5. Disposizione Automatica dello Strumento alla Destra del Modulo** `[@HUB @LOGIC]`
- [x] **3.6. Topologia Hub MiMO (Rock Pi)** `[@HUB @AUDIO @COMMS @HARDWARE]`

---

## 🎙️ Fase 4: Moduli Hardware & Microfono Interattivo
*Visualizer live microfono, pitch tracking e ingressi percussivi piezo.*

- [x] **4.1. Modulo Microfono: Soglia Interattiva su Visualizer Live** `[@HARDWARE @HUB @AUDIO]`
- [x] **4.2. Modalità Continuous Retrigger / Clock** `[@AUDIO @HUB @LOGIC]`
- [x] **4.3. Modulo Microfono: Rilevamento Pitch (Vocoder & Melodie con la Voce)** `[@AUDIO @HARDWARE]`
- [x] **4.4. Modulo Percussioni Piezo (da 1 a 5 sensori a contatto)** `[@HARDWARE @COMMS @AUDIO]`
- [x] **4.5. Presa "Strumento" sui Moduli & Fan-Out Multi-Modulo** `[@HUB @AUDIO @COMMS]`

---

## 🚀 FASE 6: Panning Naturale 360°, Touchpad Gestures & Menu Contestuale Operativo
*Obiettivo: Eliminare la sensazione di "binari rigidi" nel touchpad consentendo il movimento diagonale continuo a 360°, separare nettamente pan da zoom, e rendere funzionanti tutti i tasti del menu contestuale destro.*

- [x] **6.1. Panning Fluido Continuo 360° senza Binari Ortogonali** `[@HUB @STANDARDS]`
  - *Problema Risolto:* Su Windows i touchpad inviano pacchetti X e Y alternati. Il codice precedente scambiava i pacchetti con Y puro per scroll di rotella, attivando lo zoom indesiderato e bloccando il movimento diagonale.
  - *Implementazione:* Vettore continuo `(deltaX, deltaY)` bidirezionale in `CanvasInteraction.cpp` senza alcuna soglia o blocco su assi separati, con inerzia fisica pastello e attrito viscoso naturale.
- [x] **6.2. Separazione Netta Touchpad Pan vs Zoom vs Rotella Mouse** `[@HUB]`
  - *Touchpad a due dita:* 100% Panning 2D libero a 360° su tutto il canvas.
  - *Gesture Zoom Touchpad:* Lo zoom si attiva esclusivamente tramite gesture pinch-to-zoom nativa (`mouseMagnify`) oppure tenendo premuto `Ctrl + scorrimento due dita`.
  - *Rotella Mouse Fisico:* La rotella a scatti del mouse mantiene lo zoom immediato e naturale centrato sulla posizione del puntatore.
- [x] **6.3. Ripristino e Attivazione Azioni Menu Contestuale Tasto Destro (`CanvasContextMenu.cpp`)** `[@HUB @LOGIC]`
  - *Problema Risolto:* In JUCE, gli elementi di `juce::PopupMenu` creati con `itemID = 0` (valore di default) vengono considerati come "menu annullato", impedendo l'esecuzione della lambda callback `item.action`.
  - *Implementazione:* Assegnazione di un ID positivo incrementale univoco (`item.itemID = ++nextActionId`) a ciascun elemento del menu e verifica operativa di tutti i comandi:
    - *Aggiungi Nodo...* (Strumenti, Effetti, Hardware, Utility).
    - *Duplica Elemento* (Ctrl+C / Ctrl+V).
    - *Bypassa / Attiva Audio* (toggle PWR/BYP in tempo reale).
    - *Incolla* (Ctrl+V con offset intelligente).
    - *Seleziona Tutti* (Ctrl+A).
    - *Resetta Vista* (100% Zoom) e *Centra MiMO Core*.
    - *Pulisci Cavi Scollegati* (garbage collector delle connessioni orfane).
    - *Elimina Nodo* (CANC con rimozione immediata dal grafo).

---

## 🥁 FASE 7: Categorie Strumenti, Voci Percussive Singole & Modulo Canzone/Traccia
*Obiettivo: Riorganizzare la libreria strumenti in categorie intuitive eliminando i doppioni, consentire la selezione di singole voci percussive oltre al kit intero, e creare un modulo dedicato alla composizione musicale.*

- [x] **7.1. Riorganizzazione Gerarchica Strumenti, Nomenclatura Standard & Correzione Contatore Sidebar** `[@HUB @DATA]`
  - **Nomenclatura Professionale Standardizzata & Intuitiva:** ciascun modulo, voce ed effetto adotta un nome principale uniforme agli standard dell'industria musicale (Ableton, Logic, Eurorack, Roland, Moog, Bitwig), affiancato da un sottotitolo simpatico, chiaro e immediato per il sound design pastello:
    - *Nome Ufficiale Standard:* immediatamente riconoscibile per produttori e musicisti professionisti (es. *808 Sub Kick*, *Analog Snare*, *Hi-Hat*, *Stereo Clap*, *PolyBLEP VA Synth*, *Tape Looper*, *Step Sequencer*, *Chord Machine*, *Moog Ladder Filter*, *ZDF SVF*, *Tape Echo*, *FDN Reverb*).
    - *Sottotitolo Intuitivo & Tag di Ricerca:* descrizione amichevole (es. *"Grancassa profonda da club"*, *"Rullante vintage cordiera"*, *"Registratore a bobine continuo"*), con supporto per la ricerca rapida per sinonimi.
  - Allineamento alla Sezione 1 di `01_CATALOGO_MODULI_DSP.md` con categorie ben distinte:
    - 🥁 **Percussioni & Batteria** (Kit completo unificato + Voci singole discrete)
    - 🎹 **Tastiere & Corde Acustiche** (Warm Felt Piano, Carillon / Music Box)
    - 🎛️ **Sintetizzatori & Elettronica** (Virtual Analog PolyBLEP, Spatial Theremin 3D, Wavetable Lead)
    - 🌿 **Modellazione Fisica & Etnica** (Kalimba & Acoustic Pluck Karplus-Strong, Resonant Woodblocks)
  - Correzione del contatore visualizzato nell'header (eliminazione del disallineamento `STRUMENTI (6)` con 8 elementi visibili e rimozione definitiva di doppioni).
- [x] **7.2. Tendina Voci Percussive Singole Pre-configurate** `[@AUDIO @DATA @HUB]`
  - Possibilità di inserire il **Kit Percussioni Completo** (`ins-drum-analog`) con un solo drag (ideale per la videocamera o per il modulo piezo P1 a 5 ingressi).
  - Nuova **tendina espandibile** nella Sidebar per selezionare e trascinare sul canvas i **singoli moduli percussivi autonomi**, con sound design e controlli macro dedicati:
    - *Analog Sub Kick 808:* Pitch drop esponenziale (160 Hz -> 42 Hz) con saturazione morbida $\tanh$.
    - *Acoustic Punch Kick:* Beater transient click ad alta definizione + corpo risonante della grancassa.
    - *Analog Snare & Rimshot:* Doppio oscillatore a T-bridge + generatore di rumore filtrato passa-banda.
    - *Stereo Analog Clap:* Inviluppo multi-burst a 3 micro-colpi con decadimento riverberato stereo.
    - *Hi-Hat Analogico Chiuso & Aperto:* Banco di 6 oscillatori ad onda quadra disarmonici + filtro passa-alto a 8 kHz con gruppo choke.
    - *Analog Toms (Floor, Mid, Hi):* Modello risonante a membrana con pitch decay e controllo smorzamento.
    - *Metallic Cymbal & Crash:* Resonator metallico a pettine con coda scintillante.
    - *Percussioni Etniche / Shaker & Woodblock:* Modello stocastico a granelli e barra legnosa risonante.
- [x] **7.3. Nuovo Modulo Core: "Traccia / Canzone / Pattern" (`NodeType::TrackNode`)** `[@AUDIO @LOGIC @HUB @STANDARDS]`
  - Modulo dedicato alla composizione e all'arrangiamento di parti di brani:
    - *Nome Personalizzabile:* Doppio click sul titolo per rinominarlo (es. *"Intro Beat"*, *"Basso Funk"*, *"Melodia Strofa"*, *"Traccia 1"*).
    - *Connessione Master:* Uscita audio stereo diretta verso la base centrale MiMO con controllo di volume (0 - 150%), Mute (M) e Solo (S).
    - *Alloggiamento Strumenti & Effetti:* Presa di collegamento verso strumenti sonori ed effetti a valle, permettendo alla traccia di definire la propria catena timbrica.
    - *Porte di Controllo:* Ingressi `clock:in`, `pattern:trig`, `cv:pitch`, `gate:in` per essere pilotata dai moduli di Utility & Controllo (Sequencer, Arpeggiatore, Chord Generator).

---

## 🎛️ FASE 8: Suite Utility & Controllo, Tape Looper Animato Reel-to-Reel & Sync
*Obiettivo: Arricchire MiMO di strumenti creativi per comporre canzoni complete, implementare un Tape Looper a nastro realistico e animato, e fornire generatori ritmico-melodici sincronizzati.*

- [x] **8.1. Tape Looper Fisico & Animato a Bobine (Reel-to-Reel)** `[@AUDIO @HUB @STANDARDS]`
  - *Estetica Scheuomorfa Flat Pastello:* Due bobine aperte (reels) animate con fori stilizzati che ruotano a velocità proporzionale alla riproduzione; il nastro si trasferisce visivamente dalla bobina sinistra a quella destra.
  - *Pulsanti Vintage Operativi:*
    - `REC` (Registra audio dal vivo con LED rosso luminoso).
    - `PLAY` (Riproduce il loop registrato a nastro con LED verde).
    - `OVERDUB` (Sound-on-sound reale: sovraincisione continua con feedback di invecchiamento nastro regolabile).
    - `REVERSE` (Inverte la direzione di riproduzione all'istante, invertendo la rotazione delle bobine).
    - `HALF-SPEED / 1/2X` (Dimezza la velocità e abbassa il pitch di un'ottava stile registratore analogico).
    - `STOP` (Frena dolcemente le bobine con inerzia).
  - *Interazione Tattile:* Possibilità di toccare o frenare la bobina con il mouse per modulare il pitch (effetto nastro frenato a mano).
- [x] **8.2. Step Sequencer 8/16 a Passi (`util-step-sequencer`)** `[@AUDIO @LOGIC @HUB]`
  - Griglia ritmica a 8 o 16 passi con slider verticali pastello per Pitch (quantizzato alla scala) e Velocity, controllo Swing/Shuffle, Gate Length e Clock Divider.
  - Uscite Jack: `clock:in`, `reset:in`, `cv:pitch`, `gate:out`, `accent:out`.
- [x] **8.3. Arpeggiatore Espressivo (`util-arpeggiator`)** `[@AUDIO @LOGIC @HUB]`
  - Modalità Up, Down, Up/Down, Random Walk, Chord Repeat su 1-3 ottave, con divisioni metriche da 1/4 a 1/32 e terzine, e controllo di Latch/Hold.
- [x] **8.4. Chord Machine / Generatore di Accordi (`util-chord-generator`)** `[@AUDIO @LOGIC @HUB]`
  - Riceve note singole (da voce microfono, theremin o step sequencer) e produce istantaneamente triadi maggiori/minori, settime (Maj7, Min7, Dom7), accordi sospesi (Sus2, Sus4) e voicing jazzistici aperti (Drop-2).
- [x] **8.5. Master Clock Centralizzato con Tap Tempo (`util-master-clock`)** `[@AUDIO @LOGIC @HUB]`
  - Metronomo centrale BPM (40-240) con display LCD retroilluminato, pulsante Tap Tempo ad alta precisione e uscite pulse sincronizzate (1x, 2x, 4x, Reset).
- [x] **8.6. LFO Multi-Forma con Uscita Trigger Fine Ciclo (`util-lfo-multi`)** `[@AUDIO @LOGIC @HUB]`
  - Forme d'onda: Sinusoide, Triangolare, Rampa ascendente, Rampa discendente, Quadra, Sample & Hold (Random Walk).
  - Uscita modulazione continua `mod:out` e **nuova uscita jack `trig:eoc` (End-of-Cycle Pulse)** che emette un impulso trigger a ogni giro completo a 360°.

---

## 🧩 FASE 9: Sub-Canvas Editor (TAB / Doppio Click), Palette Micro-DSP & Gestione Preset
*Obiettivo: Permettere all'utente di entrare dentro a strumenti ed effetti, ispezionare il circuito, aggiungere componenti elementari dalla palette destra e salvare nuovi preset personalizzati.*

- [x] **9.1. Sub-Canvas Split View & Navigazione Interna** `[@HUB @STANDARDS]`
  - Premendo TAB o facendo doppio click su uno strumento o effetto selezionato, il canvas principale scorre fluidamente nella vista interna Sub-Canvas.
  - Visualizzazione dei micro-nodi DSP interni collegati da sottili fili di segnale e modulazione.
  - Tasto Esc o pressione di TAB per tornare al Canvas Principale.
- [x] **9.2. Palette Laterale Componenti Elementari Micro-DSP** `[@HUB @AUDIO @DATA]`
  - Allineamento alla Sezione 7 di `01_CATALOGO_MODULI_DSP.md`: cassetto destro dedicato contenente i blocchi elementari drag-and-drop:
    - *Oscillatori:* Sine, PolyBLEP Saw, PolyBLEP Square/PWM, Triangle, White/Pink Noise.
    - *Filtri (ZDF/TPT):* SVF 12dB (LP/BP/HP/Notch), Moog Ladder 24dB con transistor $\tanh$, Formant Vowel, Comb Resonator.
    - *Inviluppi & Dinamica:* Analog ADSR, Exponential Decay, Soft Clipper, VCA lineare/logaritmico.
    - *Tempo & Modulazione:* Fractional Delay Line, Allpass Diffuser, Micro LFO, One-pole Smoother.
    - *Matematica & CV:* Sommatore 2/4 canali, Attenuverter, S&H, Comparator.
- [x] **9.3. Barra Superiore di Gestione Preset (Header Sub-Canvas)** `[@HUB @DATA]`
  - Tre pulsanti operativi in alto a destra:
    - `[💾 SALVA PRESET]`: Sovrascrive e aggiorna la configurazione del nodo selezionato.
    - `[📄 SALVA COPIA]`: Apre un prompt rapido per salvare una nuova versione personalizzata nella libreria globale dell'utente (`User Presets`), rendendola subito disponibile nella Sidebar destra.
    - `[🔄 RIPRISTINA PRESET ORIGINARIO]`: Ricarica istantaneamente il preset di fabbrica del modulo annullando tutte le modifiche.

---

## 🔌 FASE 10: Standardizzazione Pin Jack, Input MIDI/Trig & Consistenza Visuale
*Obiettivo: Ripristinare i pin di interazione fondamentali (Trigger, 5 voci Drum, MIDI in), ripristinare la barra visualizer di segnale/livello sotto ai componenti e unificare l'ergonomia dei knob comuni.*

- [x] **10.1. Ripristino Pin Jack "TRIG" Universale sugli Strumenti** `[@HUB @AUDIO]`
  - Ripristino del pin d'ingresso a rombo `trigger:in` (o `trig:in`) su tutte le card degli strumenti sonori.
  - Permette di pilotare direttamente qualsiasi strumento tramite uscite trigger di sequenze, clock, piezo, microfono o LFO fine ciclo.
- [x] **10.2. Ripristino dei 5 Pin Jack TRIG sul Modulo Batteria Grande (`ins-drum-analog`)** `[@HUB @AUDIO]`
  - Il kit percussivo completo riacquista i 5 pin di trigger individuali dedicati sul lato sinistro della card:
    - `trig:kick` (Cassa / Kick 808)
    - `trig:snare` (Rullante / Snare)
    - `trig:clap` (Clap stereo)
    - `trig:hat` (Hi-Hat chiuso/aperto)
    - `trig:tom` (Tom / Percussione)
  - Abilita il collegamento 1:1 sia dal modulo hardware Piezo (5 pad) sia dalle dita della videocamera 3D o da sequenze poliritmiche.
- [x] **10.3. Ingresso Standard "MIDI IN" su Tutti gli Strumenti Sonori** `[@AUDIO @LOGIC @HUB]`
  - Introduzione di una presa d'ingresso dedicata `midi:in` (o `note:in` con pitch + gate) su ogni strumento.
  - Consente di connettere flussi di note ed eventi provenienti da:
    - Modulo Arpeggiatore Espressivo (`util-arpeggiator`)
    - Chord Machine / Generatore di Accordi (`util-chord-generator`)
    - Step Sequencer / Traccia Canzone (`track-node`, `util-step-sequencer`)
    - Moduli e controller MIDI esterni.
- [x] **10.4. Ripristino Barra Indicatrice di Segnale / VU-Meter Sotto ai Componenti** `[@HUB @AUDIO]`
  - Ripristino della striscia orizzontale a fondo card (barra verde/arancione attiva visibile nello screenshot dell'LFO) che visualizza:
    - Per strumenti ed effetti audio: livello di picco/RMS del segnale audio passante o generato in tempo reale.
    - Per moduli LFO e CV: valore di fase e ampiezza istantanea della modulazione.
    - Per sequencer e looper: avanzamento della testina o step corrente.
- [x] **10.5. Re-Implementazione Card LFO Multi-Onda Fedele al Layout di Riferimento** `[@HUB @AUDIO]`
  - Allineamento esatto della card `util-lfo-multi` al design consolidato (badge *"LFO CV"*, sottotitolo *"Modulazione"*, LED luminoso di stato, tasto `[X]`).
  - Tre macro-manopole disposte orizzontalmente: `Velocità` (Hz), `Forma` (Sin, Tri, Saw, Sqr, S&H), `Ampiezza` (%).
  - Uscite jack laterali e inferiori: `CV` (Modulazione continua a triangolo), `TRIG` (Impulso a rombo ad ogni ciclo) e pin di modulazione CV bottom bar.
- [x] **10.6. Uniformazione Ergonomica Knob Ripetuti (Volume / Gain Sempre Primo a Sinistra)** `[@HUB @STANDARDS]`
  - Posizionamento coerente e deterministico dei controlli standard su tutti i moduli:
    - La manopola `Volume` o `Gain / Livello` (se presente) è rigorosamente la prima in alto a sinistra.
    - Ordine macro standardizzato: [Volume / Output] -> [Parametri Timbrici / Pitch] -> [Mix / Wet / Ampiezza].

---

## 🎨 FASE 11: Color Coded Routing Gerarchico & Riprogettazione Sub-Canvas a Nodi
*Obiettivo: Dare una funzione semantica e gerarchica al colore per categoria e sottocategoria, e trasformare il Sub-Canvas (TAB) in un ambiente chiaro con nodi, porte visibili e descrizioni intuitive.*

- [x] **11.1. Color Coding Semantico e Gerarchico delle Categorie (Palette Funzionale)** `[@HUB @DATA]`
  - Assegnazione di una famiglia colore identificativa distinta per ciascuna macro-categoria:
    - 🎛️ **Strumenti Sonori:** Tonalità Terracotta / Rame / Ambra calda (con gradiente gerarchico: radice scura per Drum Kit e sfumature più chiare per synth, tastiere, acustici).
    - 🌊 **Effetti & Filtri:** Tonalità Verde Salvia / Menta / Petrolio (con gradiente: filtri scuri, modulazioni medie, riverberi/delay eterei).
    - 🎚️ **Utility & Controllo:** Tonalità Ocra / Giallo Senape / Zafferano caldo (con gradiente: clock scuro, sequencer medio, LFO e chord gen chiari).
    - 🔌 **Moduli Hardware (MiMO Core, Mic, Cam, Piezo):** Tonalità Blu Ardesia / Notte / Grafite.
  - Le sottocartelle e i singoli preset all'interno di ciascuna categoria derivano il colore partendo da una base cromatica più satura/scura per la radice e degradando armoniosamente per i componenti figli.
- [x] **11.2. Riprogettazione Grafica & Didattica del Sub-Canvas (Tasto TAB)** `[@HUB @AUDIO @STANDARDS]`
  - Sostituzione della visualizzazione astratta con un vero e proprio **micro-grafo a nodi visuali pastello**:
    - Ciascun blocco interno (Oscillatore, Filtro ZDF, Inviluppo, Saturatore, Delay) diventa un micro-nodo con titolo chiaro, badge esplicativo (es. *"OSC PolyBLEP - Genera onda a dente di sega antirumore"*, *"SVF ZDF - Taglio frequenze a 12dB"*).
    - Nodi provvisti di veri pin di ingresso e uscita (`audio:in`, `audio:out`, `cv:cut`, `gate:in`) collegati da fili visibili per comprendere istantaneamente il percorso del segnale.
    - Tooltip didattici o didascalia descrittiva che spiega esattamente cosa fa ogni blocco della catena.

---

## 🎯 FASE 12: Refinement UX/UI da Specifica Utente & Nuovi Moduli Core
*Sorgente Ufficiale: Documento "Componenti che vorrei implementare" (Pagine 1-4).*

### 🛠️ 12.1. Regole Generali di Workflow & Routing Canvas
- [x] **12.1.1. Auto-Connessione Ordinata al Modulo MiMO Core:** `[@HUB @LOGIC]`
  - Quando si trascina un nuovo modulo sul canvas, si collega automaticamente al primo nodo libero disponibile di MiMO Core in ordine crescente (es. In 1, poi In 2, In 3...). Se tutte le prese sono occupate, il modulo viene lasciato scollegato.
- [x] **12.1.2. Tasto Mute/Bypass con Pallino LED e Shortcut Tastiera `M`:** `[@HUB @AUDIO]`
  - Ogni card sul canvas possiede un pallino/LED sulla sinistra subito prima del titolo del modulo.
  - Cliccando sul pallino (o selezionando la card e premendo il tasto `M`), il modulo entra in stato **Mute/Bypass**:
    - La grafica dell'intera card si desatura e diventa più grigia/opaca.
    - Il processing audio viene bypassato a 0% CPU.
- [x] **12.1.3. Disaccoppiamento Strumenti Automatici (Modularità Rigorosa):** `[@AUDIO @HUB]`
  - Eliminare gli strumenti sintetici pre-applicati forzatamente all'interno dei moduli.
  - I moduli di controllo/input generano suono solo ed esclusivamente se uno strumento sonoro è collegato al nodo `strumento:out`.
- [x] **12.1.4. Pulizia Sidebar Destra (Rimozione Pulsanti Ridondanti):** `[@HUB]`
  - Eliminare i pulsanti interni (`[ON] Canvas`, `[+ Aggiungi]`, `Opzioni`) dalle card visualizzate nella barra laterale destra, lasciando le schede pulite, minimali e pronte al drag-and-drop.
- [x] **12.1.5. Mascheramento Occlusione Perfetta (Z-Index Rigoroso tra Card):** `[@HUB]`
  - Risolvere il problema grafico per cui le porte o i controlli di una card sottostante trapelano o si vedono attraverso la card sovrastante quando vengono sovrapposte. Ciascuna card deve disegnare un background 100% opaco che occlude completamente gli elementi con Z-Index inferiore.

### 🔌 12.2. Moduli Hardware & Canzone Specificati
- [x] **12.2.1. Modulo Batteria Piezo a Fisarmonica (Auto-Resize Dinamico):** `[@HARDWARE @HUB @AUDIO]`
  - Selettore pad piezo in testata: pulsanti `[1]`, `[2]`, `[+]` per aggiungere/rimuovere ingressi piezo.
  - Il contorno (outline) e l'altezza della card si allungano o accorciano fluidamente in base al numero di piezo attivi.
  - Per ciascun Pad:
    - Pulsante `[TEST]` per simulare il colpo.
    - Connettore `TRIG` principale (a rombo) per pilotare uno strumento.
    - Menu a tendina collassabile/espandibile che svela i due connettori modulatori dedicati (a triangolo):
      1. `Velocità Dinamica` (estratta dall'intensità del colpo).
      2. `Audio RAW` (segnale acustico puro del microfono piezoelettrico).
    - Cliccando sul pulsante verde del pad lo si rimuove e la lista si compatta o riordina fluidamente.
- [x] **12.2.2. Fix Pin I/O Modulo Microfono:** `[@AUDIO @HARDWARE]`
  - Diagnosticare e ripristinare il corretto routing di tutti i pin del modulo Microfono (`audio:out`, `cv:pitch`, `mod:envelope`), assicurando che non sia operativo solo il pin `TRIG`.
- [x] **12.2.3. Modulo Tastiera MIDI Esterna (es. Casiotone USB/DIN):** `[@COMMS @AUDIO @HUB]`
  - Modulo di interfaccia MIDI per connettere tastiere MIDI USB o convertitori hardware.
  - Riceve messaggi Note On/Off, Velocity e Pitch Bend, esponendo uscite `note:out` (pitch + gate) e `velocity:out` per suonare qualsiasi strumento o catena di effetti collegata a valle.
- [x] **12.2.4. Modulo Controller MIDI (Fader & Knob Box):** `[@COMMS @HUB]`
  - Modulo dedicato alla mappatura di controller fisici esterni (knob, fader, pad) verso i parametri macro del canvas.
- [x] **12.2.5. Modulo Libero / Sub-Master Canzone:** `[@AUDIO @LOGIC @HUB]`
  - Modulo autonomo rinominabile (es. "Strofa", "Ritornello", "Sub-Mix 1") con collegamento diretto al Master di MiMO per strutturare e arrangiare brani completi in sezioni indipendenti.

### 🌀 12.3. Nuova Suite Sequencer Avanzati
- [x] **12.3.1. Sequencer Circolare Poliritmico (Stile Bespoke `circlesequencer`):** `[@LOGIC @HUB @AUDIO]`
  - 4 anelli concentrici colorati pastello con scansione radiale rotante a lancetta.
  - **Aggiunta & Rimozione Dinamica Punti:** supporto fino a 32 step per anello con pulsanti `[+]` e `[-]`, badge contatore interattivo a ciclo rapido preset (`2, 3, 4, 5, 6, 7, 8, 12, 16, 24, 32 pt`), e click diretto sulla circonferenza dell'anello per inserire un nuovo punto nella posizione desiderata.
  - Halo di pulsazione luminosa sullo step attivo quando viene attraversato dalla testina di scansione.
  - Uscite trigger indipendenti per ciascun anello poliritmico (`trigger:ring1..4`).
- [x] **12.3.2. Drum Sequencer a Griglia:** `[@LOGIC @HUB]`
  - Sequencer dedicato a passi per grancassa, rullante, clap e hi-hat con controllo velocity per step.
- [x] **12.3.3. Note Canvas / Piano Roll Libero:** `[@LOGIC @HUB]`
  - Modulo con canvas a note per disegnare melodie e pattern liberi.

---

## 🏛️ FASE 13: Ecosistema Moduli A (Core Nativi, Sintesi Headless DaisySP, Utility Bespoke & M-VAVE FM-1)
*Obiettivo: Integrare i motori sonori di fabbrica ultra-rapidi, stabili a 60 FPS e a zero carico CPU sul PC, collegando anche il sintetizzatore tascabile economico M-VAVE FM-1.*

- [x] **13.1. Integrazione DSP Headless da DaisySP (Batteria Analogica & Karplus Pluck)** `[@AUDIO @STANDARDS]`
  - **Sorgente Open Source:** [DaisySP (Electro-Smith)](https://github.com/electro-smith/DaisySP) (Licenza MIT).
  - **Implementazione:** Wrapper `NodeAudioProcessor` C++ nativo privo di dipendenze esterne:
    - *Analog Drums 808/909:* `daisysp::AnalogBassDrum`, `daisysp::AnalogSnareDrum`, `daisysp::HiHat` con macro One-Knob su card pastello salvia (`DaisyDrumVoice.h`).
    - *Acoustic Pluck Karplus-Strong:* `daisysp::StringVoice` per suoni di chitarre acustiche, arpe e koto pilotati da MediaPipe/Piezo.
    - *Nota Riverbero (allineamento `TODO_REFACTOR_NODI_SUONO.md` 1.4):* `ReverbSC` omesso per evitare duplicazione con `Lush FDN Reverb` (`fx-riverbero-fdn`) e `Space / IR Convolver` (V4.4.5).
- [x] **13.2. Modulo Hardware Bridge: M-VAVE FM-1 USB Pocket Synth** `[@COMMS @AUDIO @HARDWARE @HUB]`
  - **Sorgenti Open Source:** [m-vave/fm1_open](https://github.com/m-vave/fm1_open), [joakimeriksson/fm1-dock](https://github.com/joakimeriksson/fm1-dock), [aroum/fm1-custom-fw](https://github.com/aroum/fm1-custom-fw).
  - **Implementazione:**
    - Riconoscimento automatico del dispositivo via USB-MIDI in `MvaveFm1Bridge.h`.
    - Card pastello dedicata nel canvas con silhouette dell'FM-1: le manopole macro e i gesti MediaPipe inviano messaggi MIDI CC (CC 74 Cutoff, CC 71 Resonance, CC 72 Decay, CC 1 FM Mod, CC 91 Reverb) per rimodulare in tempo reale i motori hardware.
    - Ritorno audio stereo dall'ingresso di linea del PC direttamente nel grafo di MiMO.
    - Salvataggio patch dump integrato nel catalogo preset e nel routing del grafo audio.
- [x] **13.3. Suite Utility Fondamentali da BespokeSynth** `[@AUDIO @LOGIC @HUB]`
  - **Sorgente Open Source:** [BespokeSynth](https://github.com/BespokeSynth/BespokeSynth) (Licenza GPLv3, presente in `Codice progetti simili/BespokeSynth-main`).
  - **Implementazione:**
    - *Autotune Vocale / Pitch Correction (`Autotalent.cpp`):* Correzione intonazione in tempo reale per voce microfonica o theremin 3D agganciata allo Scale Lock (`AutotunePitchNode.h`).
    - *BufferShuffler & Glitch (`BufferShuffler.cpp`):* Ripetizioni ritmiche, beat-repeat e stutter pastello (`BufferShufflerNode.h`).
    - *Bitcrush & Waveshaper (`BitcrushEffect.cpp`, `Waveshaper.cpp`):* Distorsione digitale armonica controllata (`BitcrushNode.h`).
    - *Scale Quantizer & Note Filter (`WhiteKeys.cpp`, `Scale.cpp`):* Filtraggio armonico immediato per prevenire note stonate (`ScaleLock.h`).

---

## 🤖 FASE 14: Suite Avanzata Componenti "Buddy" (Musical Companions & Assistenti Intelligenti)
*Obiettivo: Dotare MiMO di compagni musicali generativi di livello superiore che assistano il musicista (e il neofita) nella generazione istantanea di ritmi organici, melodie orecchiabili e progressioni armoniche perfette.*

- [x] **14.0. Buddy Master BPM & Rete di Sincronizzazione Tempo (`PinShapeType::SyncSquare` Ocra/Giallo)** `[@AUDIO @LOGIC @HUB]`
  - **Pin di Sincronizzazione Quadrato Giallo (`PinShapeType::SyncSquare`, `crayonOchre`):**
    - Aggiunto pin jack quadrato giallo/ocra sul **lato sinistro** di tutti i moduli dipendenti dal tempo: *Sequencer Circolare Radiale, Step Sequencer 8/16, Drum Grid Sequencer, Note Canvas / Piano Roll, Arpeggiatore, Tape Looper a Bobine, Generatore Accordi, Buddy Grids Drummer, Buddy Marbles Melody, Buddy Stochas Sequencer, Buddy Parsimonious Chord, Multi-Wave LFO, Track Node, Buffer Shuffler FX, Stereo Tape Delay FX*.
    - Tipizzazione semantica rigorosa: i pin quadrati gialli si collegano solo ad altri pin quadrati gialli con cavo dedicato color ocra/giallo, con supporto al fan-in (un singolo master distribuisce il tempo a tutti i moduli collegati).
  - **Nuovo Modulo Companion: "Buddy Master BPM" (`buddy-bpm`):**
    - Card pastello sketchbook in tinta `crayonOchre` nel catalogo laterale *"Buddy Companion"*.
    - *Potenziometro Rotativo Pastello:* Controllo fluido e continuo del tempo da 30.0 a 300.0 BPM con indicatore circolare graduato.
    - *Schermo LCD Digitale Interattivo:* Visualizzazione leggibile del valore BPM corrente.
    - *Digitazione Diretta da Tastiera:* Cliccando con il mouse direttamente sullo schermo LCD, si attiva l'editing testuale (il valore lampeggia), permettendo di digitare il numero esatto (es. `128`, `140.5`) e confermare con `Invio` (oppure `Esc` per annullare).
    - *Frecce di Incremento/Decremento:* Pulsanti tattili `[ < ]` e `[ > ]` a sinistra e a destra dello schermo per variare il tempo a scatti di 1 BPM (o 5 BPM tenendo premuto Shift).
    - *Pin Jack di Uscita:* Pin quadrato giallo `sync:bpm` sul lato destro e pin a rombo `trigger:clock` per pilotaggio di clock pulse a 24 PPQN / quarti.
    - *Metronomo Ritmico Visivo:* Indicatore a 4 punti LED pulsanti in tempo reale sul beat della battuta.
  - **Audio DSP Thread-Safe (`BuddyBpmNode.h` & `AudioEngine.h`):**
    - Valore atomico di clock a zero lock nel callback audio real-time.
    - Propagazione istantanea del BPM a cascata su tutti i nodi connessi non appena il valore viene modificato o il cavo viene innestato.

- [x] **14.1. Rhythmic Buddy: Topographic Drummer (Mutable Instruments GRIDS)** `[@AUDIO @LOGIC @HUB]`
  - **Sorgente Open Source:** [pichenettes/eurorack/grids](https://github.com/pichenettes/eurorack/tree/master/grids) (Licenza MIT).
  - **Concetto Chiave:** Generatore ritmico basato su una mappa bidimensionale interpolata di pattern registrati da batteristi umani (funk, rock, hip-hop, afrobeat, techno).
  - **Card Pastello nel Canvas:**
    - Pad tattile 2D con coordinate `[Mappa X]` e `[Mappa Y]` (pilotabile via mouse o da mano MediaPipe 3D a mezz'aria).
    - Slider pastello di `Densità` per Cassa, Rullante e Hi-Hat + manopola `Caos` (variazioni umane).
    - Uscite Jack discrete: `trig:bd`, `trig:sd`, `trig:hh` + `cv:accent` (`GridsDrummerNode.h`).
- [x] **14.2. Melodic Buddy: Compositore Generativo con "Déjà Vu" (Mutable Instruments MARBLES)** `[@AUDIO @LOGIC @HUB]`
  - **Sorgente Open Source:** [pichenettes/eurorack/marbles](https://github.com/pichenettes/eurorack/tree/master/marbles) (Licenza MIT).
  - **Concetto Chiave:** Generatore procedurale di melodie e ritmi organici legati a scale musicali consonanti.
  - **La Funzione Magica "Déjà Vu":**
    - Manopola a sinistra: genera costantemente nuove idee melodiche senza mai ripetersi.
    - Manopola a destra: "cattura" l'idea ascoltata e la blocca in un loop ciclico perfetto (4, 8 o 16 battute), creando all'istante il riff o il ritornello del brano.
  - **Uscite Jack:** `clock:out`, `gate:out`, `trig:out` e uscite di pitch melodico `cv:pitch` quantizzato (`MarblesMelodyNode.h`).
- [x] **14.3. Polyrhythmic Buddy: Sequencer Multi-Traccia Probabilistico (Surge STOCHAS)** `[@LOGIC @HUB]`
  - **Sorgente Open Source:** [surge-synthesizer/stochas](https://github.com/surge-synthesizer/stochas) (Licenza GPLv3, C++ / JUCE puro).
  - **Implementazione:**
    - Sequencer avanzato a lunghezze asimmetriche (da 1 a 16 step) per poliritmie ipnotiche continue.
    - Probabilità percentuale su ciascun colpo (es. 80% colpo base, 20% ghost note/fill) e controllo di swing pastello.
    - Micro-timing e groove humanize nativo sincronizzato al sample-rate (`StochasSequencerNode.h`).
- [x] **14.4. Harmonic Buddy: Assistente Accordale a Voice Leading Perfetto (PARSIMONIOUS)** `[@LOGIC @AUDIO @HUB]`
  - **Sorgente Open Source:** [AyazEarley/Parsimonious](https://github.com/AyazEarley/Parsimonious) (Licenza MIT, C++ / JUCE).
  - **Concetto Chiave:** Calcolo armonico basato su teoria dei grafi e relazioni neo-Riemanniane (*Tonnetz*).
  - **Implementazione:** Generatore di progressioni accordali ricche (Pop, Neo-Soul, Ambient Modal, Cinematic) con conduzione voci a spostamento minimo di semitono per evitare salti paralleli, voicing Drop-2 o Wide, e sintesi polifonica interna (`ParsimoniousChordNode.h`).

---

## ⚡ FASE PRIORITARIA (IMMEDIATA): Song Part Mixer, Routing Audio Reale, Zero Auto-Wiring, Gruppi Ctrl+G, Buddy Steps, Note Precise & Organizzazione Moduli
*Priorità assoluta: Richiesta utente immediata da implementare prima delle successive fasi pianificate.*

- [x] **P.1. Disconnessione Audio Rigorosa (Zero Suoni senza Connessione al Master)** `[@AUDIO @STANDARDS]`
  - I componenti audio (strumenti, effetti, utility) che non hanno un percorso attivo di cavi collegato al nodo `MASTER OUT` rimangono completamente muti.
  - Eliminazione totale della somma forzata automatica "fantasma" all'interno del callback `audioDeviceIOCallbackWithContext`.
  - Solo i nodi il cui segnale raggiunge effettivamente `master-out` (direttamente o attraverso catene di effetti, mixer o tracce) generano output sui diffusori.
- [x] **P.2. Rimozione di Tutti i Collegamenti Automatici al Drop** `[@HUB @STANDARDS]`
  - Quando un componente viene trascinato dalla libreria o rilasciato sul canvas, viene posizionato pulito e scollegato, senza creare cavi automatici verso Rock Pi o moduli centrali.
  - Pieno controllo tattile e manuale dell'utente su ciascun collegamento patch via cavo.
- [x] **P.3. Audit & Eliminazione Componenti Duplicati** `[@DATA @HUB]`
  - Revisione del catalogo per rimuovere doppioni o componenti obsoleti (es. fusione di `util-master-clock` in `buddy-bpm`, harmonizzazione di `node-submaster` col nuovo mixer a canali, pulizia delle voci percussive).
  - Conservazione e valorizzazione solo dei componenti migliori e più performanti.
- [x] **P.4. Sottocartelle & Sezioni Gerarchiche nella Sidebar Destra** `[@HUB @DATA]`
  - Riorganizzazione della barra laterale in comode sottocartelle collassabili/espandibili (📁) per categoria:
    - *Strumenti:* Tastiere & Corde, Sintetizzatori, Batteria & Percussioni.
    - *Effetti:* Filtri & EQ, Dinamica & Saturazione, Spazio & Modulazione, Pitch & Glitch.
    - *Utility:* Sequencer & Ritmo, Armonia & Modulazione, Performance & Canzone.
    - *Buddy Companion:* Master Clock & Steps, Assistenti Generativi.
- [x] **P.5. Modulo di Controllo Passi & Componente "Buddy Master Steps" (`buddy-steps`)** `[@LOGIC @AUDIO @HUB]`
  - Nuovo modulo companion con estetica sketchbook e potenziometro dedicato al numero di passi (1-32 / 64).
  - Schermo LCD digitale interattivo con digitazione diretta da tastiera (click sullo schermo, digitazione del numero, Invio per confermare, Esc per annullare).
  - Frecce `[ < ]` e `[ > ]` a sinistra e destra per incrementare/decrementare a scatti unitari.
  - Pin quadrato di sincronizzazione passi (`sync:steps`) collegabile all'ingresso dei sequencer (Circolare, Drum Grid, Step, Stochas) per controllarne la lunghezza in tempo reale.
- [x] **P.6. Aggiornamento Module Designer Web con Salvataggio Diff Modifiche** `[@HUB @DATA @DEVOPS]`
  - Aggiornamento di `mimo_module_designer.html` e `mimo_designer_library.js` con i nuovi componenti (Mixer, Buddy BPM, Buddy Steps, ecc.).
  - Implementazione pulsante "Salva Modifiche" che genera e scarica un file compatto (`mimo_designer_changes.json`) contenente solo le proprietà e i componenti modificati dall'utente, per una rapida trasposizione in C++.
- [x] **P.7. Presa di Uscita Audio (`audio:out`) su Tutti gli Strumenti** `[@AUDIO @HUB]`
  - Aggiunto il pin jack circolare `audio:out` sul lato destro di tutti gli strumenti sonori (`InstrumentNode`).
  - Consente di collegare lo strumento al mixer, a un effetto in serie (come un filtro ZDF o un riverbero) o direttamente al master output.
- [x] **P.8. Sostituzione Filtro Iniziale con "Song Part Mixer" Multi-Canale** `[@AUDIO @HUB @LOGIC]`
  - All'avvio del programma, al posto del vecchio filtro fisso `ZDF State Variable Filter`, viene istanziato un Mixer a canali dinamici collegato al `MASTER OUT`.
  - Pulsanti `[+]` e `[-]` per aggiungere o togliere canali a piacimento in base alle parti della canzone da arrangiare.
  - Manopole standard per ciascun canale: Volume/Gain, Pan, Mute, Solo, EQ a 3 bande o Send.
  - Etichetta testuale modificabile sopra ciascun canale per denominare la parte musicale (es. *"Batteria"*, *"Basso"*, *"Chitarra"*, *"Lead"*, *"Pad"*).
- [x] **P.9. Shortcut `Ctrl + G` per Raggruppamento Visivo (Nome & Ridimensionamento)** `[@HUB @STANDARDS]`
  - Premendo `Ctrl + G` con uno o più nodi selezionati nel canvas viene creato un gruppo visivo stile sketchbook.
  - Riquadro pastello con bordo tratteggiato che racchiude i nodi, testata con nome modificabile (doppio click), maniglia di ridimensionamento in basso a destra e trascinamento unificato dell'intero gruppo.
- [x] **P.10. Intonazione Precisa degli Strumenti & Selezione Nota sui Nodi Trigger** `[@AUDIO @LOGIC]`
  - Calibrazione delle frequenze degli strumenti su note musicali precise (standard MIDI pitch / scala temperata).
  - Possibilità di selezionare la nota musicale target (es. C3, D#3, A4) per i nodi trigger e sul pulsante "SUONA NOTA / TEST" di ciascun modulo.

---

## Fase P.11 — Refactor Filtri (Alternativa A), Inventario & Nuovi Filtri DSP ad Alto Impatto `[@AUDIO @HUB @LOGIC]`

- [x] **P.11.1. Architettura "Alternativa A" per Tutti i Moduli Effetto/Filtro** `[@AUDIO @HUB]`
  - Rimozione definitiva di `TAB` e `innerBlocks` dagli effetti: tutti i filtri espongono direttamente le proprie manopole (`directParams`) sul nodo del canvas, senza limite fisso sul numero di manopole (dimensionate in modo personalizzato per ciascun filtro).
  - **100% Manopole Modulabili:** ogni singola manopola di ogni filtro (sia esistenti che nuovi) deve avere un proprio pin di modulazione dedicato (`mod:<key>`) sul nodo per essere controllata da LFO, inviluppi, sequencer o Buddy.
  - **Auto-Splice & Auto-Reconnect:** rilasciando un filtro sopra un cavo o un nodo audio si inserisce automaticamente in serie; eliminando il filtro dal canvas, il segnale audio si ricollega automaticamente al nodo precedente/successivo.

### Inventario Filtri & Effetti Già Implementati (`Source/Audio/Modules/Effects/` & `PresetCatalog.cpp`)
1. `fx-filtro-svf` — **ZDF State Variable Filter** (`SVFFilter.h`): filtro 12dB/oct pulito. Manopole attuali: `vol`, `mix`, `cutoff`, `res` *(da verificare/esporre `mode` LP/BP/HP per renderlo chiaramente udibile e distinto dal Ladder)*.
2. `fx-moog-ladder` — **Transistor Ladder Filter 24dB** (`MoogLadderFilter.h`): filtro caldo 4-poli passa-basso con saturazione a transistor. Manopole: `vol`, `drive`, `mix`, `cutoff`, `res`.
3. `fx-saturazione-soft` — **Tape Saturator & Overdrive** (`SoftSaturator.h`): distorsione armonica calda a nastro/triodo. Manopole: `vol`, `mix`, `drive`, `tone`.
4. `fx-bitcrush` — **Vintage Lofi Bitcrusher** (`BitcrushNode.h`): riduzione bit-depth e sample rate. Manopole: `vol`, `mix`, `crush`, `downsample`.
5. `fx-autotune` — **Vocal Auto-Pitch Correction** (`AutotunePitchNode.h`): quantizzazione pitch su scala. Manopole: `vol`, `mix`, `speed`, `scale`.
6. `fx-shuffler` — **Buffer Shuffler & Beat Repeat** (`BufferShufflerNode.h`): glitch, stutter e ripetizioni probabilistiche. Manopole: `vol`, `mix`, `grid`, `repeats`, `chance`.
7. `fx-chorus-bbd` — **BBD Stereo Ensemble Chorus** (`BBDChorus.h`): modulazione stereo analogica a doppio LFO. Manopole: `vol`, `mix`, `rate`, `depth`.
8. `fx-eco-nastro` — **Tape Echo & Ping-Pong Delay** (`StereoTapeDelay.h`): delay stereo con flutter e filtro nel feedback. Manopole: `vol`, `mix`, `time`, `fb`.
9. `fx-riverbero-fdn` — **Lush FDN Reverb** (`LushReverb.h`): riverbero ad alta densità FDN. Manopole: `vol`, `mix`, `room`, `damp`.

### Candidati Open-Source Esaminati & Analisi Anti-Ripetizione
- **Candidati valutati:**
  - *DaisySP (`libs/DaisySP/Source/Filters/`, MIT):* `Soap` (`soap.h` — filtro risonante allpass/bandpass del 2° ordine), `OnePole` (`onepole.h` — 6dB/oct).
  - *Mutable Instruments (MIT):* Modal / Comb Resonator (`Rings` / `Elements`), Dual-Peak / Morph Filter (`Ripples`).
  - *Airwindows (MIT):* `Capacitor2` (LP/HP non lineare analogico a condensatore), Formant / Vowel Filter.
  - *ChowDSP (BSD-3-Clause):* Korg MS-20 Sallen-Key / Diode Acid Filter (WDF).
  - *Signalsmith DSP (MIT):* Precision Parametric / Tilt EQ (`Biquad`).
- **Scartati per evitare ripetizioni:**
  - ❌ *DaisySP `OnePole` (6dB/oct)*: effetto troppo sottile rispetto a `SVFFilter` (12dB) e `MoogLadderFilter` (24dB).
  - ❌ *Signalsmith `Biquad` generico*: ridondante rispetto a `SVFFilter` e all'EQ 3-bande già presente nel Mixer.
- **Selezionati (5 nuovi filtri ad alto impatto sonoro, zero sovrapposizioni):**
  - Tutti i seguenti filtri producono una trasformazione timbrica immediata e inconfondibile, con manopole custom (tutte attive sul DSP e ciascuna dotata di nodo `mod:<key>`):

- [x] **P.11.2. MS-20 Sallen-Key / Diode Acid Filter (`fx-ms20-acid`, da ChowDSP WDF)** `[@AUDIO @HUB]`
  - **Carattere sonoro:** aggressivo, risonante, con auto-oscillazione a diodi e saturazione asimmetrica (opposto al carattere morbido del Moog Ladder).
  - **Manopole + Nodi `mod:<key>`:** `Cutoff LP` (`cutoff_lp`), `Cutoff HP` (`cutoff_hp`), `Peak / Res` (`res`), `Diode Drive` (`drive`), `Mix` (`mix`), `Volume` (`vol`).
- [x] **P.11.3. Formant / Vocal Vowel Filter (`fx-formant-vowel`, da Airwindows / banchi risonanti paralleli)** `[@AUDIO @HUB]`
  - **Carattere sonoro:** trasforma qualsiasi synth, basso o batteria in formanti vocali cantate (`A - E - I - O - U`).
  - **Manopole + Nodi `mod:<key>`:** `Vowel Morph` (`vowel`), `Formant Shift` (`shift`), `Resonance Q` (`res`), `Vocal Drive` (`drive`), `Mix` (`mix`), `Volume` (`vol`).
- [x] **P.11.4. Tuned Comb / Modal Resonator (`fx-comb-resonator`, da Mutable Instruments `Rings`-style)** `[@AUDIO @HUB]`
  - **Carattere sonoro:** trasforma percussioni, rumore o segnali brevi in corde pizzicate, tubi metallici e risonanze armoniche accordate.
  - **Manopole + Nodi `mod:<key>`:** `Pitch / Freq` (`pitch`), `Decay / Feedback` (`decay`), `Damping` (`damp`), `Structure / Inharm` (`structure`), `Mix` (`mix`), `Volume` (`vol`).
- [x] **P.11.5. Resonant Allpass Phaser (`fx-soap-phaser`, da DaisySP `soap.h`)** `[@AUDIO @HUB]`
  - **Carattere sonoro:** movimento stereo a tacche risonanti (phaser/notch sweep) con LFO interno, distinto dal `BBDChorus`.
  - **Manopole + Nodi `mod:<key>`:** `Center Freq` (`freq`), `Bandwidth / Q` (`bw`), `LFO Rate` (`rate`), `Depth` (`depth`), `Feedback` (`fb`), `Mix` (`mix`), `Volume` (`vol`).
- [x] **P.11.6. DJ Analog Tilt / Capacitor2 Isolator (`fx-capacitor-tilt`, da Airwindows `Capacitor2`)** `[@AUDIO @HUB]`
  - **Carattere sonoro:** sweep bipolare istantaneo (`Passa-Basso <- Neutro -> Passa-Alto`) con calore non lineare a condensatore per build-up e transizioni DJ.
  - **Manopole + Nodi `mod:<key>`:** `Tilt / Sweep` (`tilt`), `Resonance` (`res`), `Warmth / Drive` (`drive`), `Mix` (`mix`), `Volume` (`vol`).

---

## Fase P.12 — Architettura Strumenti Casio Casiotone CT-S200 (400 Timbri / SF2-SFZ) `[@AUDIO @HUB @DATA]`
- **Specifica Salvata:** [`ct_s200_sound_bank_spec.json`](mimo_hub_juce/Resources/ct_s200_sound_bank_spec.json) (400 timbri + 12 Dance Music Voices, 16 categorie da `PIANO` a `DRUM SET`).
- [x] **P.12.1. Motore SoundFont SF2/SFZ (`TinySoundFont` / `tsf.h` header-only):** `[@AUDIO]`
  - Integrare `TinySoundFont` nel DSP JUCE con supporto polifonico, Bank Select + MIDI Program Change (`000-127` per GM1 + banchi dedicati 1..400) e fallback procedurale `MelodicSynthVoice` / `AnalogDrumKit` se nessun `.sf2` è caricato.
- [x] **P.12.2. Riorganizzazione Catalogo Strumenti (16 Categorie CT-S200):** `[@HUB @DATA]`
  - Ristrutturare le categorie della sidebar `Strumenti` rispecchiando le 16 famiglie CT-S200 (`PIANO`, `ELECTRIC PIANO`, `CHROMATIC PERC.`, `ORGAN`, `GUITAR`, `BASS`, `STR/ORCHESTRA`, `ENSEMBLE`, `BRASS`, `REED/PIPE`, `SYNTH-LEAD`, `SYNTH-PAD`, `INDIAN`, `ETHNIC`, `GM TONES`, `DRUM SET`) + selettore rapido numero timbro (`001–400`) sul nodo strumento.
- [x] **P.12.3. Mappatura MIDI Program Change & Dance Voices:** `[@AUDIO @HUB]`
  - Esporre `Program Change` / `Bank` modulabile e collegabile dalla `Tastiera MIDI USB` (`hw-midi-keyboard`) e dai Companion/Sequencer.
- [ ] **P.12.4. Futuro Modulo Simulato `M-VAVE FM-1 Synth`:** `[@HARDWARE @HUB @AUDIO]`
  - Rimosso temporaneamente dalla Sidebar finché non si dispone dell'hardware fisico; pianificata futura reintroduzione con simulazione DSP dedicata e riproposizione grafica fedele dello chassis M-VAVE FM-1 *(rimandato al Backlog V5)*.
  - *Nota evoluzione SoundBank locale:* il banco open-source effettivamente integrato usa **14 categorie / 198 preset** documentati in [`mimo_soundbank_manifest.json`](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Resources/soundfonts/mimo_soundbank_manifest.json) e [`LICENSES_CREDITS.txt`](file:///h:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/mimo_hub_juce/Resources/soundfonts/LICENSES_CREDITS.txt) (con i file binari `.sf2` esclusi da Git via `.gitignore`).

---

- [x] **14.5. Harmonic Intelligence & Scale Awareness (da HELIO WORKSTATION)** `[@LOGIC @DATA]`
  - **Sorgente Open Source:** [helio-fm/helio-workstation](https://github.com/helio-fm/helio-workstation) (Licenza GPLv3, C++20 / JUCE).
  - **Implementazione:** Algoritmi di consapevolezza armonica capaci di suggerire le note e gli accordi più consonanti in base alla memoria melodica del brano.
- [x] **14.6. Master Clock & Song Director (da IMPROMPTU MODULAR)** `[@LOGIC @HUB]`
  - **Sorgente Open Source:** [MarcBoule/ImpromptuModular](https://github.com/MarcBoule/ImpromptuModular) (Licenza GPLv3).
  - **Moduli da Estrarre:**
    - *Clocked:* Generatore di clock master sample-accurate a jitter zero con divisori metrici (1/2, 1/4, 1/8, terzine, shuffle).
    - *Phrase-Seq:* Sequencer strutturale a blocchi di brano (*Intro -> Strofa -> Ritornello -> Outro*) che scambia automaticamente le scene e i preset del canvas MiMO in base all'avanzamento della canzone.

---

## 🔮 FASE 15: Prospettiva Futura — Moduli B (Host VST3/CLAP & Marketplace) & Moduli C (Scripting Community)
*Nota Operativa: Questa fase verrà analizzata e pianificata in dettaglio insieme una volta completata e validata operativamente la suite dei Moduli A.*

- [x] **15.1. Architettura Moduli B: Host Trasparente VST3/CLAP ("Plugin Bridge")** `[@AUDIO @HUB]`
  - Incapsulamento di `juce::AudioPluginFormatManager` per caricare plugin esterni acquistati o gratuiti (Serum, FabFilter, Kontakt, Vital).
  - Auto-Skinning pastello a 4 macro manopole con pulsante opzionale `[Mostra GUI Originale]` per sound design profondo.
- [x] **15.2. Pannello "Marketplace dei Plugin" (Settings / Dock Inferiore)** `[@DATA @HUB]`
  - Piattaforma integrata in MiMO Hub per la scoperta, l'installazione e la gestione di plugin e banchi sonori open-source verificati dalla community.
- [x] **15.3. Architettura Moduli C: Scripting Engine / Formati Aperti per la Community** `[@LOGIC @DEVOPS]`
  - Motore di interpretazione leggero per caricare al volo script di controllo o algoritmi sonori senza necessità di ricompilare l'eseguibile di MiMO.

---

## 🚀 PIANO IMPLEMENTAZIONI MIMO V4 (Migrazione Incrementale Zero-Rotture)
*Riferimento Normativo:* [12_MIMO_V4_MASTER_VISION.md](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/Architecture/12_MIMO_V4_MASTER_VISION.md)
> **Vincolo *Strangler Fig*:** nessuna demolizione della GUI o dell'audio attuale. Ogni fase si affianca al codice esistente, compila in `Release` con codice di uscita `0` e lascia `MiMO Hub.exe` testabile dal vivo.

---

### 🎨 FASE V4.1: Theme Engine (Fase A), 6 Colori Funzionali & Library Manager
*Obiettivo: Dare un significato funzionale immediato ai colori (Light/Dark), centralizzare il tema in JSON e dotare MiMO di un gestore cartelle ordinato senza toccare i moduli audio esistenti.*

- [x] **V4.1.1. Theme Engine Fase A (`theme.json` + Token Semantici)** `[@HUB @DATA @STANDARDS]`
  - Creare `Source/GUI/ThemeManager.h / .cpp` e il preset base `Resources/themes/default_sketchbook.json`.
  - Spostare colori, raggi, spessori e font di `MiMOLookAndFeel` su token letti da `theme.json` (con fallback identico allo stile attuale).
  - Applicare guard-rail automatici: 6 tinte famiglia obbligatoriamente distinguibili, calcolo contrasto testo `>= 4.5:1` su qualsiasi sfondo e forme dei pin (`▲ ● ◆ ■ ⬟ ⬡`) inviolabili.
- [x] **V4.1.2. Migrazione ai 6 Colori Funzionali Ortogonali & Legenda Interattiva** `[@HUB @STANDARDS]`
  - Allineare nodi, pin, cavi e badge alle 6 famiglie ufficiali:
    - 🔵 Input & Sensori (`#0EA5E9` / `#38BDF8`, `▲` CV)
    - 🔴 Strumenti + Sotto-sezione Sampler (`#E05A47` / `#F27464`, `⬟` Note / `●` Audio)
    - 🟣 Effetti Audio (`#8B5CF6` / `#A78BFA`, `●` Audio)
    - 🟡 Tempo & Buddy (`#D99B26` / `#F4B942`, `■` Sync / `◆` Trigger)
    - 🟢 Mix & Uscita (`#2E9E6B` / `#4ADE80`, `●` Master)
    - 🩷 Visual & Luci (`#EC4899` / `#F472B6`, `⬡` Video/DMX)
  - Applicare la regola *Card Neutra / Colore come Segnale* (saturazione = attivo, desaturato = Mute/Bypass, tinta 15–20% = gruppi/sottocartelle) e inserire una Legenda Colore accessibile in-app.
- [x] **V4.1.3. Gestore Cartelle Globale (`LibraryManager`) & Setup Guidato** `[@DATA @HUB]`
  - Creare `Source/Data/LibraryManager.h / .cpp` con rilevamento cartelle `VST3` di sistema, creazione gerarchica `Documenti/MiMO/` (`Samples`, `SoundFonts`, `MIDI`, `ImpulseResponses`, `Visuals`, `Community`, `Themes`), pannello *Impostazioni → 📁 Librerie & Cartelle* (multi-cartella per tipo + riscansione) e wizard 1-click al primo avvio.
- [x] **V4.1.4. Verifica Build Release & Regressione Zero-Rotture** `[@DEVOPS @HUB]`
  - Compilazione CMake/MSVC `Release` (exit `0`) e controllo visivo di tutti i moduli, pin e cavi esistenti in Light e Dark mode.

---

### 🧱 FASE V4.2: Passaporto Unico `.mimomod`, Kit Mattoncini UI & De-Monolitizzazione
*Obiettivo: Unificare l'identità dei moduli (GUI + Audio + Rock Pi + AI) eliminando la scrittura manuale di ogni card in 5 file C++ diversi.*

- [x] **V4.2.1. Schema & Parser `.mimomod` (`manifest.json` + `layout.json`)** `[@DATA @STANDARDS]`
  - Creare `Source/Data/MimoModSchema.h / .cpp` per leggere identità, famiglia, motore (`native_cpp`, `vst3_clap_bridge`, `lua_script`, `cmajor_dsp`, `isf_glsl_shader`), porte I/O, parametri (`tier: "basic" | "expert"`, `min/max/default/unit/curve`, `description`), slot `rockpi_macros` (1..8) e layout su griglia `8px` (`1U–4U`).
- [x] **V4.2.2. Kit Mattoncini UI & Auto-Renderer Data-Driven** `[@HUB @STANDARDS]`
  - Creare `Source/GUI/AutoModuleRenderer.h / .cpp` con i mattoncini standard accessibili: `Manopola` (reset doppio-click + valore numerico + pin `▲`), `Slider`, `Toggle/Switch`, `Tendina`, `LCD numerico`, `Waveform`, `Pad`, `VU-Meter`, `Gruppo` e interruttore *Base / Esperto* (*Progressive Disclosure*).
  - Affiancare `AutoModuleRenderer` ai renderer esistenti in `CanvasNodeRenderer` senza rompere i moduli legacy.
- [x] **V4.2.3. Snellimento Modulare di `AudioEngine.h` e `CanvasNodeRenderer.cpp` (< 1.000 righe)** `[@STANDARDS @AUDIO @HUB]`
  - Estrarre `Source/Audio/NodeProcessorFactory.h / .cpp` da `AudioEngine.h` e suddividere i renderer legacy secondo la regola Anti-Monolite (`11_CODEBASE_STRUCTURE_STANDARDS.md`).
- [x] **V4.2.4. Migrazione Pilota su `.mimomod` (1 Strumento, 1 Effetto, 1 Buddy)** `[@AUDIO @HUB @DATA]`
  - Validare parità sonora/grafica, modulazioni CV, Undo/Redo, salvataggio patch e compilazione `Release`.

---

### 🛠 FASE V4.3: 4ª Tab `DESIGN` (Workbench a Griglia Vincolata & Ponte AI)
*Obiettivo: Portare la progettazione e ispezione dei moduli direttamente dentro MiMO Hub con vincoli intelligenti, automazioni e scambio diretto con Antigravity o AI esterne.*

- [x] **V4.3.1. 4ª Tab `🛠 DESIGN` & Toggle *Modalità Creatore* nelle Impostazioni** `[@HUB @LOGIC]`
  - Aggiungere `ActiveTab::Design` e `Source/GUI/DesignWorkbenchView.h / .cpp` (attiva in sviluppo; nascosta di default per utenti finali e attivabile da *Impostazioni → Modalità Creatore*).
- [x] **V4.3.2. Workbench a 3 Colonne, Griglia `8px` (`1U–4U`) & Anteprima Multi-Vista** `[@HUB @STANDARDS]`
  - **Sinistra:** apertura di qualsiasi modulo esistente (con spiegazione di ogni controllo), creazione nuovo modulo da template di famiglia e tavolozza mattoncini.
  - **Centro:** banco a griglia rigida `8px` con testata fissa obbligatoria (LED Bypass + Titolo + Badge Famiglia), spaziature minime protette (`>= 32px` desktop / `>= 44px` live), switch anteprima *Studio Base / Espansa / Rock Pi 3.5" (480×320)* e tasto `▶ Prova Suono Live`.
- [x] **V4.3.3. Inspector, Spiegazioni Funzionali & Automazioni Intelligenti** `[@HUB @LOGIC @DATA]`
  - Aggiungere una Manopola genera automaticamente pin `▲ mod:<key>`, doppio-click reset, voce in `manifest.json` e slot Macro se marcata *Base*; cambiare Famiglia aggiorna colore, porte I/O standard e `Mix Dry/Wet`; marcare come ritmico aggancia `■ sync:bpm`.
- [x] **V4.3.4. Salvataggio Diretto su File & `🤖 Copia Specifica per AI`** `[@DATA @HUB]`
  - `💾 Salva nei File del Progetto` aggiorna `layout.json` / `manifest.json` con aggiornamento immediato in `STUDIO`.
  - `🤖 Copia Specifica per AI` esporta negli appunti il prompt completo (layout + spiegazioni + specifiche `Lua`/`Cmajor`/`ISF`) pronto per Antigravity o AI esterne.

---

### 🎙️ FASE V4.4: Suite Sampling (`🔴 Strumenti → Sampler & Audio`), Moduli Paralleli & *Scope Lock*
*Obiettivo: Rendere il sampling immediato per principianti ed espressivo per live con webcam/piezo, mantenendo il sistema a 6 colori.*

- [x] **V4.4.1. Motore Sample Lock-Free & Recinto sulla Rotella (*Scope Lock*)** `[@AUDIO @HUB @DATA]`
  - Creare `Source/Audio/SampleBufferCache.h / .cpp` (decodifica `.wav/.mp3/.flac/.ogg` su worker thread in background e swap atomico zero-glitch nel callback audio).
  - Implementare il widget *Scope Lock* riutilizzabile: blocca l'escursione `0%–100%` della rotella su una *Cartella/Sottocartella*, un *Tag* o una *Playlist Preferiti `⭐`* per uso sicuro con webcam ed encoder.
- [x] **V4.4.2. `Single Sampler` (Drop su Canvas + One-Shot/Melodia + `● REC`)** `[@AUDIO @HUB]`
  - Trascinare un file audio dal PC sul canvas crea automaticamente il modulo carico; commutabile `Colpo` / `Melodia` polifonica, waveform con `Start`/`End`, `Intonazione`, `Decay`, `Reverse`, `Loop`, `● REC` rapido da microfono/ingresso e stato UX `File Mancante → [Ricollega]`.
- [x] **V4.4.3. `Folder Sampler` (Cartelle Annidate + Tendina + Rotella Modulabile)** `[@AUDIO @HUB @DATA]`
  - Collegato al `LibraryManager` con menu a tendina gerarchico (cartelle/sottocartelle), *Scope Lock* e rotella `Sample` modulabile (`▲`) a zero scricchiolii.
- [x] **V4.4.4. `Sample Pad Rack` (4–8 Pad per Piezo), `Beat Slicer` & `Granular Cloud`** `[@AUDIO @HUB @HARDWARE]`
  - `Sample Pad Rack`: 4–8 pad drag-and-drop con volume, pitch e ingressi `◆` per il Modulo Piezo P1.
  - `Beat Slicer`: taglio automatico transienti in 4–16 fette sincronizzate al BPM (`■`) + `● REC`.
  - `Granular Cloud`: sintesi granulare 3D (`Posizione`, `Densità`, `Dimensione Grano`, `Freeze` + `● REC`) nativa per Modulo Occhio.
- [x] **V4.4.5. Moduli Paralleli a Libreria (`MIDI Groove & Chord Player`, `Space / IR Convolver`, `Wavetable Morph Synth`)** `[@AUDIO @LOGIC @HUB]`
  - Applicare la stessa ergonomia *Cartella + Tendina + Rotella con Scope Lock* a pattern `.mid` (🟡 Tempo & Buddy), *Impulse Response* `.wav` via `juce::dsp::Convolution` (🟣 Effetti) e wavetable `.wav` (🔴 Strumenti).

---

### 🔌 FASE V4.5: Plugin Esterni Fluidi (VST3/CLAP), Community Zero-Server (7 Categorie) & `Cmajor` JIT
*Obiettivo: Eliminare ogni attrito sui plugin di terze parti e collegare la Community a database aperti gratuiti a costo server zero.*

- [x] **V4.5.1. Flusso VST3/CLAP "Libreria Diretta → Guscio MiMO → Finestra Nativa → Tocca e Collega"** `[@AUDIO @HUB]`
  - Esporre i plugin scansionati per nome direttamente nelle categorie della libreria (eliminando la card vuota *"VST3 Bridge"*), con Guscio MiMO (4–8 Macro modulabili, bypass, VU-meter), apertura GUI originale a 1 click, auto-learn `+ Collega parametro` e predisposizione formato **CLAP**.
- [x] **V4.5.2. Tab `COMMUNITY` a 7 Categorie Simmetriche & `.mimopack` Self-Contained** `[@DATA @HUB]`
  - Riorganizzare `CommunityView` / `CommunityMarketplace` nelle 7 categorie (Strumenti, Effetti, Tempo & Buddy, Sample & Kit, Visual & Luci, Patch & Scene, Temi & Skin), export/import `.mimopack` con sample impacchettati e **Degradazione Elegante** (sostituzione guidata se manca un VST3 commerciale).
- [x] **V4.5.3. API Gratuite Commercial-Safe & Auto-Smistamento Download** `[@COMMS @DATA @HUB]`
  - Integrare connettori **Freesound.org API (filtro CC0 + pre-ascolto)**, **Registro Open su GitHub (`index.json` + Releases)** e directory **OpenAIR (IR) / VST3-CLAP-SF2 open-source**.
  - Smistare automaticamente ogni file scaricato nella sottocartella corretta del `LibraryManager` in base a Tag e Categoria.
- [x] **V4.5.4. Prototipo Motore Audio JIT `Cmajor` per Plugin Utenti/AI** `[@AUDIO @DEVOPS]`
  - Valutare e integrare il runtime sandboxed `Cmajor` dentro `.mimomod` per compilare al volo in memoria DSP audio scritti da utenti o AI senza compilatori esterni.

---

### 🩷 FASE V4.6: 3° Binario Visual & Luci, Ponte Rock Pi 3.5" & Theme Engine Fase B
*Obiettivo: Estendere MiMO a visual generativi e luci da palco senza impattare l'audio, completare il ponte hardware live e abilitare i futuri asset grafici disegnati a mano.*

- [x] **V4.6.1. Binario 3 Disaccoppiato (Visual & Light Engine + Pin Esagono `⬡` Magenta)** `[@HUB @AUDIO @STANDARDS]`
  - Creare thread/loop grafico-rete dedicato a 60 FPS che legge solo telemetria atomica dal thread audio (Peak, Beat, Pitch, Gate, Landmark 3D) a zero impatto sulla latenza audio.
- [x] **V4.6.2. `Camera / Video In`, `Visual & Clip Folder Deck` & Shader `ISF / GLSL`** `[@HUB @HARDWARE @DATA]`
  - Riutilizzo feed webcam già attivo, sfoglio cartelle video/GIF/immagini/shader con *Scope Lock*, e parser JSON **ISF (Interactive Shader Format — MIT)** con generazione automatica delle manopole modulabili.
- [x] **V4.6.3. Uscite Palco (`Stage Projector Out`, `WLED` Wi-Fi & `Art-Net / DMX`)** `[@HUB @COMMS]`
  - Seconda finestra fullscreen pulita per proiettore/TV (predisposta per Spout/Syphon) + invio dati luci verso strisce LED `WLED` (UDP/HTTP) e fari `Art-Net DMX`.
- [x] **V4.6.4. Ponte Macro Unificato Rock Pi 3.5" (& Avviso Offline *MiMO Lite*)** `[@HARDWARE @COMMS @LOGIC]`
  - Mappatura automatica delle 4–8 `rockpi_macros` di qualsiasi `.mimomod` / VST3 / Sampler su display SPI 480×320 ed encoder fisici (con PC nascosto ai live), più avviso trasparente se una Scena offline richiede PC/VST3.
- [x] **V4.6.5. Theme Engine Fase B (Asset Pack Disegnati a Mano)** `[@HUB @DATA]`
  - Estendere `theme.json` con cartella `assets/` per manopole e icone **SVG vettoriali**, cornici/texture **9-Slice** in cache a 60 FPS e sticker personalizzabili sul canvas senza degrado allo zoom.

---

## 🎼 FASI V4.7 → V4.11: Flusso Integrale "Canzone Completa" (Pro Studio × Intuitività MiMO)
*Principio guida: Portare un musicista dall'idea grezza al master finito senza trasformare MiMO in una DAW grigia: meccaniche anticonvenzionali native MiMO ("Aria Condivisa", Cattura Retrospettiva, Mappa della Canzone, Automazioni Gestuali, Spettro Anti-Mascheramento) + Progressive Disclosure (Base immediato / Esperto a 1 click), nel rispetto del vincolo Strangler Fig.*

### ⏱️ FASE V4.7: Fondamenta da Studio — Trasporto Globale, "Aria Condivisa", Progetto `.mimosong` & Pulizia Nodi Suono
*Obiettivo: Dare al musicista un cuore ritmico e tonale unico per tutto il brano, un salvataggio progetto affidabile e chiudere le ultime pulizie dei nodi esistenti.*

- [x] **V4.7.1. Barra di Trasporto Globale, Metronomo/Count-in, Tasto `PANIC` & "Aria Condivisa" (*Ambient Sync*)** `[@LOGIC @AUDIO @HUB]`
  - Slim bar superiore non invasiva: `▶ Play / ■ Stop` (`Spazio`), `⏮ Bar 1`, `● Rec` (`R`), `Loop A–B`, contatore `Battuta : Beat : 16°`, `BPM`, `Metrica` (`4/4, 3/4, 6/8, 5/4, 7/8`), `Tonalità & Scala Globale` di progetto, **Metronomo udibile con Count-in (1–2 battute)** instradabile sul bus Cuffie/Cue e pulsante rosso **`PANIC`** (*All Notes Off* + flush code audio).
  - **Meccanica Anticonvenzionale "Aria Condivisa" (*Ambient Sync*):** tutti i sequencer, looper, Buddy ed effetti tempo-dipendenti nascono agganciati implicitamente a Play/Stop, fase Battuta 1, BPM e Scala del progetto (zero spaghetti di cavi ocra/verdi). Innestare un cavo fisico su `sync:bpm` o `sync:chord` fa scattare automaticamente l'*Override Locale* del singolo nodo per libertà modulare totale.
- [x] **V4.7.2. Pulizia & Allineamento Nodi Suono Residui (da `TODO_REFACTOR_NODI_SUONO.md` 1.1, 2.2, 3.4)** `[@AUDIO @HUB @LOGIC]`
  - **Clock Divider (`1.1`):** mantenere `buddy-bpm` (sincronizzato al Trasporto Globale) come riferimento tempo e convertire `util-clocked-master` in un **Clock Divider / Trigger Multiplier** (`sync:bpm` in, manopole `div1`, `div2`, `div3`, `swing` e 3 uscite `trigger:div1..3`).
  - **Effetti Tempo-Dipendenti & Categorie (`2.2` + `3.4`):** dotare `fx-shuffler` e `fx-eco-nastro` di pin `sync:bpm` (più *Ambient Sync*), verificare lo scaling normalizzato `0..1` rispetto alle unità mostrate su `fx-autotune` e `fx-shuffler`, e collocare `ut-looper-tape` nella sottocartella chiara *Registrazione & Performance Audio*.
- [x] **V4.7.3. Gestione Progetto Canzone (`.mimosong`), Auto-Save & *Collect All*** `[@DATA @HUB @LOGIC]`
  - Ciclo completo *Nuovo / Apri / Salva / Salva Versione (`v1`, `v2_mix`)* con indicatore `dirty state` (`•`) e conferma anti-perdita alla chiusura.
  - **Auto-Save periodico + Crash Recovery** al riavvio e funzione **"Raccogli Tutti i File" (*Collect All & Save*)** per impacchettare sample, registrazioni audio e IR dentro la cartella progetto senza mai rompere riferimenti.
- [x] **V4.7.4. Audio I/O Multi-Canale, Precisione Controlli, Tastiera QWERTY & Audition Rapido** `[@AUDIO @HARDWARE @HUB]`
  - Pannello *Impostazioni → 🎧 Audio & MIDI Studio*: driver ASIO/CoreAudio/WASAPI, Sample Rate, Buffer Size, **Ingressi Multi-Canale** (In 1 Voce, In 2 Chitarra, In 3–4 Synth) e **Uscite Separate** (`Main 1–2` + `Cuffie / Cue 3–4`), **CPU DSP % + contatore dropout (XRuns)** e **Compensazione Latenza (PDC)** automatica per VST3 e `IR Convolver`.
  - **Tastiera Musicale QWERTY** attivabile con 1 shortcut per suonare lo strumento selezionato senza tastiera esterna + **Pre-ascolto Rapido (*Audition*)** cliccando sample/preset in sidebar.
  - **Precisione da Studio universale:** `Shift + Drag` per micro-regolazioni, `Doppio Click` per reset o digitazione numerica diretta (`-3.5 dB`, `440 Hz`), e pulsante **`A/B`** su strumenti ed effetti.

---

### 🎹 FASE V4.8: Composizione Espressiva — Piano Roll Polifonico, Cattura Live (MIDI + Voce/Audio) & Micro-DSP Reale
*Obiettivo: Permettere di scrivere accordi, melodie espressive, batterie dinamiche e registrare voce o strumenti reali direttamente a tempo nel progetto.*

- [x] **V4.8.1. Upgrade `PianoRollNode` → Polifonico, Multi-Ottava & Editor a Cassetto Espandibile** `[@LOGIC @AUDIO @HUB]`
  - Evolvere `PianoRollNode` da monofonico 1 ottava / gate fisso 65% a **polifonico completo** (accordi + melodie), multi-ottava scrollabile con **evidenziazione note della Scala di Progetto** (e toggle *Blocca in Scala* per principianti), **durata variabile delle note** (trascinamento coda), **corsia Velocity** e **Micro-Timing / Humanize**.
  - Sul canvas resta una card pulita con anteprima delle note; il tasto `⤢` (o doppio click) apre un cassetto inferiore comodo per l'editing di precisione senza abbandonare il canvas.
- [x] **V4.8.2. Registrazione MIDI Live (`● REC`), *Cattura Retrospettiva 30s* & Drum Grid Dinamica** `[@LOGIC @AUDIO @HUB]`
  - Registrazione in tempo reale dentro `PianoRollNode` e `DrumGridSequencerNode` da Tastiera MIDI USB, QWERTY, Piezo o Modulo Occhio con **Overdub**, **Count-in** e **Quantize Elastico (0%–100%)** per correggere senza irrigidire il groove.
  - **✨ Anticonvenzionale — *Cattura Retrospettiva* ("Salva gli Ultimi 30s"):** *(Nota evolutiva: implementata in V4.8.2 e poi intenzionalmente rimossa nello Step 1 della `TIMELINE` in [`13_TIMELINE_AND_GHOST_HANDS_SPEC.md`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/Architecture/13_TIMELINE_AND_GHOST_HANDS_SPEC.md) per evitare contesa/interferenze sui buffer del microfono, lasciando un unico `● REC` pulito).*
  - **Upgrade `DrumGridSequencerNode`:** aggiungere **Velocity per colpo** (barra verticale in cella), **Probabilità %** e **Ratchet / Flam** (rullate in 1 gesto).
- [x] **V4.8.3. Nuovo Modulo `🎙️ Vocal & Audio Track` (Registrazione Lineare Multi-Take)** `[@AUDIO @HUB @DATA]`
  - Modulo dedicato (famiglia 🔴 *Strumenti → Sampler & Audio*) per incidere **voce, chitarra, fiati o synth hardware** sincronizzati alle battute dell'intera canzone (oltre i brevi loop del `Tape Looper`).
  - Waveform agganciata alla griglia battute, **Monitoring a bassa latenza** (Direct/Auto), **Punch-in / Punch-out** su intervallo battute, taglio non-distruttivo con maniglie **Trim + Fade-in/out** e **Multi-Take rapido** (*Take 1..N* con switch istantaneo e scelta della migliore).
- [x] **V4.8.4. Sub-Canvas Micro-DSP Reale (`TODO_REFACTOR_NODI_SUONO.md` 3.5)** `[@AUDIO @HUB @STANDARDS]`
  - Trasformare il Sub-Canvas di sound design in un **Sub-Graph DSP realmente eseguibile** (completando i blocchi `Moog Ladder`, `Soft Clipper/VCA`, `Sommatore CV`, `S&H` e rimuovendo eventuali blocchi puramente decorativi), così ogni modifica ai micro-nodi produce suono reale ed è salvabile negli *User Presets*.

---

### 🗺️ FASE V4.9: Arrangiamento Organico MiMO — "Mappa della Canzone", Varianti Pattern & Automazioni Gestuali
*Obiettivo: Trasformare un'idea o un loop di 4 battute in una canzone completa dall'Intro all'Outro senza duplicare moduli né riempire il canvas di cavi.*
*(Nota evolutiva: il cassetto iniziale `SongMapDrawer` e il tasto `AUTO` separato introdotti qui sono stati successivamente assorbiti ed evoluti nella Tab dedicata **`TIMELINE`** + `StudioGhostOverlay` descritti nel **Piano Consolidato F** qui sotto).*

- [x] **V4.9.1. Evoluzione `PhraseDirectorNode` → `🗺️ Song Map` (Sezioni Illimitate, Pattern `A–D` & Progressioni Armoniche)** `[@LOGIC @AUDIO @HUB]`
  - Superare il limite di 8 blocchi, 5 scene e 1 solo accordo fisso: timeline a **blocchi/sezioni illimitati** (*Intro → Strofa 1 → Pre-Rit → Ritornello → Bridge → Outro*) trascinabili, duplicabili e colorabili, con **progressione di accordi multi-battuta** per sezione (editabile o generata da `Parsimonious` / `Harmonic Director`).
  - **Varianti Pattern (`A / B / C / D`) & Matrice Presenza:** ogni sequencer/strumento ospita varianti leggere `A–D`; nella *Song Map* (apribile come vista inferiore o switch rapido `Canvas / Canzone / Mixer`) accendi/spegni tracce e scegli il pattern attivo per sezione **senza duplicare i moduli sul canvas**.
  - **Transizioni Musicali Perfette:** cambio sezione quantizzato al battito 1 della battuta successiva + **Tail Spillover** (le code di delay e riverbero sfumano naturalmente nella nuova sezione senza tagli bruschi).
- [x] **V4.9.2. Automazioni "Dipinte & Gestuali" (*Motion Recording* su Manopole, MIDI & Webcam 3D)** `[@LOGIC @AUDIO @HUB @HARDWARE]`
  - Premendo `● AUTO` in riproduzione, i movimenti su qualsiasi manopola, fader Mixer, controller MIDI o **mano davanti alla Webcam 3D** vengono registrati come curve fluide (con smoothing anti-gradino) legate alla sezione o all'intera *Song Map*.
  - Corsia visuale ridisegnabile a mano libera o per punti di Bézier (build-up, filtri, fade) con bypass istantaneo per singolo parametro.
- [x] **V4.9.3. Anti-Spaghetti su Brani Complessi: Gruppi Collassabili ("Track Card") & Connessioni Bus Nominate** `[@HUB @STANDARDS]`
  - Evolvere i Gruppi `Ctrl+G` in **Contenitori Collassabili**: con 1 click un'intera catena (Sequencer + Strumento + Effetti) si chiude in una **Track Card compatta** con VU-Meter, Mute, Solo, Volume e 4 Macro principali, mantenendo il canvas pulito anche con 16+ tracce.
  - **Badge Bus Wireless (`→ Bus Spazio`):** opzione per rimpiazzare cavi ripetitivi (Mandate effetti / Sync) con tag cliccabili e leggibili sul pin.

---

## 📦 ARCHIVIO PIANI CONSOLIDATI IMPLEMENTATI (Oltre V4.6 / V4.9)
*Tutte le grandi architetture e feature sviluppate e integrate in `MiMO Hub` fino al commit `5a26364`, raccolte qui per avere un quadro tecnico completo di come ogni sistema è stato implementato.*

### 📌 PIANO CONSOLIDATO A — Nodi, Pin & Matrice Compatibilità Rigorosa `[@HUB @AUDIO @LOGIC]`
*Riferimento: [`Architecture/12_NODI_PIN_E_CONNESSIONI.md`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/Architecture/12_NODI_PIN_E_CONNESSIONI.md)*

- [x] **A.1. Tassonomia a 6 Famiglie Segnali & Funzione Unica `arePinsCompatible`:**
  - Doppia codifica forma/colore rigida su tutto il canvas: `audio:*` (`AudioCircle`), `midi:*` (`MidiPentagon` Lilla), `trigger:*` (`TriggerDiamond` Arancio Fiamma), `mod:*`/`cv:*`/`param:*` (`ModulationTri`), `sync:bpm` Ocra / `sync:steps` Lilla / `sync:chord` Verde (`SyncSquare`, mai incrociabili tra sottotipi), `inst:*` (`HardwareLink` Ciliegia).
  - La stessa funzione `arePinsCompatible` governa illuminazione pin compatibili (senza attenuare gli altri), snap magnetico e drop del cavo.
- [x] **A.2. Regola Ibrida `inst:in` vs `audio:out` sugli Strumenti:**
  - Quando uno strumento è collegato tramite `inst:in` a un Modulo Hardware (`hw-*`), il suo `audio:out` sparisce dal nodo e l'audio esce direttamente dentro `audio:out` del modulo padre (zero rischi di suono doppio). Se `inst:in` è libero, `audio:out` è attivo per il routing su Effetti o `SongMixer`.
- [x] **A.3. Canali Piezo Separati, `[STP | RST]` & Inoltro Audio-Thread Reale:**
  - Canali audio distinti `audio:piezo_raw_1..5` per elaborare separatamente i singoli pad piezo.
  - Selettore cliccabile `TRIG: STP | RST` su tutti i sequencer/buddy con `trigger:in`.
  - Inoltro audio-thread reale di note MIDI (`midi:out`) e trigger (`trigger:*`) da `GridsDrummerNode`, `MarblesMelodyNode`, `StochasSequencerNode`, `ParsimoniousChordNode`, `PianoRollNode` (con `NoteOff` reale), `StepSequencer`, `Arpeggiator` e `ChordGenerator`, più stato reale `mod:gate` su Tastiera MIDI.

---

### 📌 PIANO CONSOLIDATO B — Suite Computer Vision & Gesture AI Multi-Sensore (MediaPipe) `[@HARDWARE @COMMS @HUB]`
*Riferimenti: [`12_NODI_PIN_E_CONNESSIONI.md`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/Architecture/12_NODI_PIN_E_CONNESSIONI.md) · `mimo_hub_juce/Resources/mediapipe/` (`hand_landmarker.task`, `face_landmarker.task`, `pose_landmarker_lite.task`)*

- [x] **B.1. `hw-eye` (*Modulo Mani AI*):** tracking mani DX/SX via Shared Memory zero-copy con lock identità/chiralità DX/SX, 5 dita, coordinate `X/Y/Z`, Tilt, Fist e trigger pinch dedicati.
- [x] **B.2. Moduli Volto AI (`face_landmarker.task`):**
  - `hw-brows` (**Sopracciglia AI**): `lift` / `furrow` indipendenti DX/SX + tilt + trigger dedicati.
  - `hw-eyes` (**Occhi & Sguardo AI**): aperture/blink DX/SX indipendenti, sguardo continuo iridi `gaze_x`/`gaze_y` e doppio blink.
  - `hw-smile` (**Sorriso AI**): intensità sorriso simmetrica e DX/SX, larghezza bocca e apertura mascella.
  - `hw-mustache` (**Baffi AI**): arriccio e micro-guizzi labbro superiore DX/SX/centro.
- [x] **B.3. `hw-body` (*Modulo Corpo Intero AI*, `pose_landmarker_lite.task`):** baricentro/testa, braccia DX/SX, gambe DX/SX con interruttore ON/OFF per categoria/uscita sullo stesso stream video condiviso.
- [x] **B.4. Moduli Gesture AI a Bassissima Latenza (One-Euro + Isteresi):**
  - `hw-gest-hands`: pose statiche DX/SX (`fist`, `open`, `thumb_up/down`, `victory`, `point`, `gun`, `shaka`, `rock`, `ok`) + movimenti in aria (`snap`, `swipe`, `wave`, `clap`, velocità mani).
  - `hw-gest-face`: wink DX/SX, sorpresa, frown, sorriso, kiss, smirk, cenni testa (`tilt/yaw/pitch`, `nod`, `shake`).
  - `hw-gest-body`: braccia alzate, T-Pose, inclinazione busto, energia, salto, squat, passi/ginocchia DX/SX.
  - `hw-gest-social`: interazioni multi-persona (2–3 persone / 4 mani + 3 corpi in parallelo: *High Five, Fist Bump, Hands Touch, Handshake, Shoulder Tap, Head Pat, Hug Close*, distanze e conteggio persone con raggi visivi di contatto).

---

### 📌 PIANO CONSOLIDATO C — Visual Pipeline Live FX, Doppio Ingresso Video & Beat Sync `[@HUB @HARDWARE]`
*Estensione della Fase V4.6 (`Source/Visual/VisualCameraInput.*`, `VisualEffectProcessor.*`, `VisualLightEngine.*`)*

- [x] **C.1. Fix Aspect Ratio Webcam & Doppio Ingresso Video:** correzione proporzioni camera e selettore ingresso video secondario (`VisualCameraInput`).
- [x] **C.2. Catena `visual:in -> visual:out` verso Stage Projector & 10 Effetti Live:**
  - Instradamento completo della catena visual verso `Stage Projector Out` + 10 shader/effetti camera in `VisualEffectProcessor`: *RGB Split Glitch, Acid Thermal, Kaleido Mirror 8x, Neon Edge Glow, Cyber Halftone, VHS CRT Retro, Mirror Tunnel Echo, Solarize Pop Art, Liquid Wave Warp, Neon Pulse Overlay*.
- [x] **C.3. Modulo `Visual Beat Pulse`:** 4 modalità visive reattive al ritmo (*Zoom Punch, Flash Bianco, Invert Strobe, Hue Shockwave*) sincronizzate a `trigger` e `sync:bpm`.

---

### 📌 PIANO CONSOLIDATO D — Redesign Ritmo, Matematica CV (Stile Blender) & Style Hand Director (Fasi R1–R5) `[@LOGIC @AUDIO @HUB]`
*Sorgenti: `RhythmUtilityNodes.h`, `BuddyMathNode.h`, `BuddyStyleDirectorNode.h`, `MusicStylePresets.h`, `BuddyMathUi.cpp`, `RhythmSeqModuleUi.cpp`, `RhythmSeqMelodicUi.cpp`*

- [x] **D.1. Suite Ritmica & Fix Sequencer:** aggiunti `EuclideanTriggerNode` (`buddy-euclidean` con algoritmo Euclideo $E(k, n, rot)$), `TriggerRouterNode` e `TriggerButtonNode`; anelli dinamici sul `Circle Sequencer`, fix `Arpeggiator`/`TrigRouter` e allineamento colori delle card `Buddy BPM/Steps/Chord` ai rispettivi pin sync.
- [x] **D.2. `Buddy Math` Stile Blender (`buddy-math`):** 16 operazioni matematiche CV (*Add, Subtract, Multiply, Divide, MultiplyAdd, Power, Modulo, Sine, Invert, Absolute, Minimum, Maximum, SmoothMin, GreaterThan, LessThan, MapRange*) con arità dinamica `1..3` ingressi (`mod:a/b/c`) e clamp `[0..1]`, affiancato da `BuddyInvertNode`, `BuddyNumberNode` e fix routing CV.
- [x] **D.3. `Buddy Style Hand Director` (`buddy-style-director`):** regia musicale per stile (6 preset in `MusicStylePresets.h`: *House, Techno, Hip-Hop, Trap, Lo-Fi, Afro*) che mappa Mano 1 su progressione accordi/variazione pattern e Mano 2 su energia/densità/ratchet con limiti Min/Max e sync automatico BPM/Steps/Chord.

---

### 📌 PIANO CONSOLIDATO E — `Vocal Sketch Buddy` & Regola Unificata Input Esterni `[@AUDIO @HARDWARE @HUB]`
*Riferimento: [`Architecture/00_MIMO_MASTER.md`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/Architecture/00_MIMO_MASTER.md) (Regola 7) · `VocalSketchBuddyNode.*`, `VocalOnnxTranscriber.*`, `AudioStudioModal.*`, `InputChipWidget.h`*

- [x] **E.1. `Vocal Sketch Buddy` (`buddy-vocal-sketch`):** trasforma canticchio e beatbox in note MIDI (`midi:out`), trigger ritmici (`trigger:kick/snare/hat`), auto-BPM, tonica/scala e accordi per battuta (`sync:chord`), con modalità *Melody / Beatbox / FullIdea*, pre-ascolto della registrazione, motore DSP nativo + wrapper opzionale ONNX (`VocalOnnxTranscriber`) e passaporto `.mimomod` in `Resources/modules/buddy-vocal-sketch/`.
- [x] **E.2. Regola Unificata Input Esterni & Settings Master (`AudioStudioModal`):**
  - Tutti i moduli con microfono/webcam ereditano l'**Input Master di Default** (tab *Ingressi & Audio Master*), attivano `MicWorker`/`CameraWorker` **on-demand** appena presenti sul canvas o in REC, ed espongono un **chip compatto cliccabile** (`InputChipWidget`) per stato reale e override granulare sul singolo nodo.
  - Cattura microfono unica (`AudioEngine::pushMicrophoneAudio(..., sourceSampleRate)`) con conservazione `sourceSampleRate` e resampling per prevenire distorsioni o rallentamenti.

---

### 📌 PIANO CONSOLIDATO F — Tab `TIMELINE`, `● REC` Unificato, Cancello `SongMixer` & `👻 Ghost Hands` (Step 1–4 + M1–M4) `[@HUB @AUDIO @LOGIC @DATA]`
*Riferimenti normativi: [`Architecture/13_TIMELINE_AND_GHOST_HANDS_SPEC.md`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/Architecture/13_TIMELINE_AND_GHOST_HANDS_SPEC.md) · [`Architecture/14_TIMELINE_MIXER_DAW_GUIDELINES.md`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/Architecture/14_TIMELINE_MIXER_DAW_GUIDELINES.md)*

- [x] **F.1 (Step 1) — Pulizia Fondamenta:** rimozione definitiva dei buffer circolari `30s` retrospettivi e del vecchio cassetto `SongMapDrawer`/`AUTO` dalla barra trasporto, lasciando un unico `● REC` pulito senza contesa sul microfono.
- [x] **F.2 (Step 2 / M1) — Motore `● REC` Unificato & Cancello `SongMixer`:**
  - Implementati `TimelineModel` + serializzazione `.mimosong`, `TimelineRecorder` (cattura simultanea WAV 24-bit/48kHz via `ThreadedWriter` lock-free + FIFO MIDI/Auto) e `TimelinePlaybackEngine`.
  - **Regola Cancello `SongMixer`:** in `TIMELINE` entrano e registrano **solo** le catene collegate a un canale del `SongMixer` (i `NestedEffect` in serie diventano pillole/catena FX sulla traccia, mai tracce separate); se un cavo viene staccato dopo la registrazione, la traccia resta protetta con badge `⚠ Scollegata dal Mixer`.
- [x] **F.3 (Step 3 / M2) — Tab `TIMELINE` DAW a 3 Dock, Top Bar a 5 Cluster & 7 Tool:**
  - `TimelineToolbar`: 5 cluster con Split-Button Snap, menu `+ Crea` / `⚡ Edit` / `Tracce Globali`, overflow automatico `▶` e Hint Bar.
  - **7 Tool:** `Smart`, `Paint`, `Cut`, `Mute`, `Range`, `Slip`, `Scrub` + switch `Base | Pro`, Minimap overview, Barra Sezioni e Ruler `A–B`.
  - **3 Dock richiudibili:** Dock Sinistro `TimelineInspectorDock` (`I`: sorgenti, catena FX bypassabile, Channel Strip, swap strumento), Dock Destro `TimelinePickerDock` (`P`: Drag&Drop moduli, Pattern, Gesti 3D) e Cassetto Basso (`E` Detail Editor / `M` `TimelineMixerDrawer` orizzontale con fader, pan, VU live, `R/M/S` e striscia Master).
  - Sincronizzazione 1:1 con i Gruppi `Ctrl+G` (`TrackCardGroupUi`) visualizzati come Tracce Cartella collassabili.
- [x] **F.4 (M3) — Editor Curve Gesti 3D (`TimelineGestureEditor`):** modificatori non distruttivi sulle automazioni registrate (*Smooth, Fade Edges, Scale Range, Quantize Steps, Invert, Overlay LFO*), Link Pill umano ricollegabile in 1 click ad altri parametri e salvataggio/riuso di Clip Gesto nel Picker `P`.
- [x] **F.5 (M4) — `TimelinePianoRoll` Pro & Detail Audio Editor (`TimelineDetailEditor`):**
  - Piano Roll polifonico nel cassetto inferiore (`TimelinePianoRoll*`) con *Scale Fold*, *Ghost Notes*, *Quantize/Strum/Humanize/Legato*, corsia Velocity e zoom/scroll indipendente.
  - Audio Editor con Trim, Slip, Clip Gain, **5 curve Fade** (`Lin, Pow, Log, Exp, S-Crv`), Pitch Transpose e Multi-Take Comping; persistenza preferenze layout/dock.
- [x] **F.6 (Step 4) — `👻 Ghost Hands` & Micro-Timeline in `STUDIO` (`StudioGhostOverlay`):** disattivata di default (`Ghost`); se attiva mostra la Micro-Barra top `38px` (Sezioni, Scrubber, Loop A–B) e anima i controlli/gesti 3D registrati sul canvas con stati `GHOST`, `OVERRIDE` (*Touch-to-Override* + *Ripristina Ghost*) e `WRITE` (durante `● REC`).

---

### 📌 PIANO CONSOLIDATO G — Restyle `LIVE`, `COMMUNITY`, `StudioUiPrimitives` & Crediti Open Source `[@HUB @DATA]`
*Sorgenti: `StudioUiPrimitives.h`, `LiveAlbumView.*`, `CommunityView.*`, `THIRD_PARTY_CREDITS.md`, `Resources/soundfonts/LICENSES_CREDITS.txt`*

- [x] **G.1. Unificazione UI & Schede:** introduzione di `StudioUiPrimitives.h`, restyle di `LiveAlbumView` (Polaroid, slot `S1–S5`, filtri) e `CommunityView` (layout master-detail 7 categorie, pacchetti `.mimopack`, ricerca/sync), più inventario completo licenze/attribuzioni in [`THIRD_PARTY_CREDITS.md`](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/THIRD_PARTY_CREDITS.md).

---

### 🎚️ FASE V4.10: Mixing Essenziale (Allineata alla `TIMELINE`)
*Obiettivo: Completare gli strumenti di dinamica su `STUDIO` / `TIMELINE` evitando ridondanze con ciò che il Mixer e i Dock DAW già offrono.*

- [x] **V4.10.0. Console Mixer, Channel Strip, EQ 3-Bande & Bus Gruppi *(Già coperti da `TIMELINE` + `SongMixer`)*:** `[@HUB @AUDIO]`
  - La vecchia specifica `V4.10.2` (Vista Console Espansa, Channel Strip/FX, EQ 3-bande su `MixerChannel` e Gruppi collassabili `Ctrl+G`) è già soddisfatta da `TimelineMixerDrawer` (`M`), `TimelineInspectorDock` (`I`) e `TrackCardGroupUi`; eventuali mandate parallele/Aux restano gestibili direttamente col routing modulare a cavi in `STUDIO`.
- [x] **V4.10.1. Modulo Effetto `Compressor & Sidechain` (`fx-compressor`):** `[@AUDIO @HUB @STANDARDS]`
  - Unico tassello dinamico mancante nella suite `Source/Audio/Modules/Effects/`: vista Base (*Compatto, Punch, Mix Parallelo*) + Esperto (*Threshold, Ratio, Attack, Release, Knee, Auto-Makeup*), **Gain Reduction Meter** visibile e pin dedicato **`audio:sidechain`** per ducking kick→basso/synth in 1 cavo e controllo dinamico voce/batteria.
- [x] **V4.10.2. Modulo Effetto `Parametric EQ + Spettro RTA` (`fx-parametric-eq`) & Assistente Visivo Anti-Mascheramento ("Spettro Sovrapposto"):** `[@AUDIO @HUB @STANDARDS]`
  - **5 Bande Interattive + Spettro RTA Live:** High-Pass / Low-Cut (`Off / 12 / 24 dB/oct`) + 4 bande parametriche trascinabili direttamente sullo spettro FFT live (Drag = Freq/Gain, Rotella = Q, Doppio Click = Reset).
  - **Assistente Visivo Anti-Mascheramento ("Spettro Sovrapposto"):** sovrappone in tempo reale lo spettro di un secondo canale (via pin **`audio:ref`** oppure selettore zero-cavi sui canali del `SongMixer`), evidenziando le zone di conflitto frequenziale con suggerimento chiaro in linguaggio naturale (*"Sovrapposizione ~220 Hz — scava qui o usa Sidechain"*).

---

### 💿 FASE V4.11: Chiusura Hub — Master Safety Limiter & Export Canzone
*Obiettivo: Portare la canzone fuori da MiMO come file audio finito e condivisibile prima del Feature Freeze.*

- [x] **V4.11.1. Master Safety Limiter & `MONO` Check (Versione Snella):** `[@AUDIO @HUB]`
  - True-Peak Limiter protettivo trasparente sul bus Master (affiancato a `softClipTanh`) + tasto rapido **`MONO`** per il controllo di compatibilità fase/mono, senza appesantire l'UI con metering broadcast avanzato.
- [x] **V4.11.2. Esportazione Canzone (`WAV` / `Stems` / `MIDI`) da Menu Progetto & Click Destro in `TIMELINE`:** `[@AUDIO @DATA @HUB]`
  - **Menu Progetto in alto a sinistra (`ProjectBarHud`):** voce **`Esporta...` (`WAV` / `Stems` / `MIDI`)** per esportare tutto ciò che è nella `TIMELINE` — Master Stereo (`WAV 24-bit`, opzione normalizzazione e *Tail* finale), **Stems Multitraccia** (un WAV sincronizzato per ciascun canale del `SongMixer`) oppure **`.mid`** delle tracce MIDI.
  - **Esportazione Granulare da Click Destro (`TimelineContextMenu`):** cliccando con il tasto destro su una traccia/componente nella `TIMELINE`, opzione rapida per esportare nello stesso formato (`WAV` / `MIDI`) **solo quella singola linea/traccia** (eventualmente includendo la sua catena FX).

---

### 👁️ FASE V4.12: MiMO Eye V2 — Tracking Ultra-Robusto (Tutti i Moduli), Gesti Naturali, Controlli Luce Live & Modulo Crowd / Spazio Pubblico (Low-Latency First)
*Obiettivo: Portare l'intero sottosistema di visione (`mediapipe_worker.py`, `MiMOEyeServer.*`, `MiMOEyeDrawer.*`, `MainComponent.cpp`) a livello stage/mostra con latenza minima, boot istantaneo, zero scambi di identità su tutti i moduli, controlli luce manuali/auto in Shared Memory, nuovi gesti umani naturali e nuovo modulo multi-persona `MiMO Crowd / Spazio & Pubblico`.*

- [x] **V4.12.1. Boot Istantaneo & Ottimizzazione Latenza Core (`mediapipe_worker.py`, `MiMOEyeServer.cpp`):** `[@HARDWARE @COMMS @HUB]`
  - **Caricamento Lazy Face/Pose:** all'avvio caricare solo `hand_landmarker.task` (e `NvidiaMaxinePoseEngine` se attivo), differendo `face_landmarker.task` e `pose_landmarker_lite.task` in background dopo la notifica `hands_ready = true` (o on-demand all'attivazione dei relativi nodi).
  - **Warm-Up TFLite/XNNPACK Pre-Webcam:** eseguire 1 inferenza dummy `64×64` subito dopo il create del detector per pre-compilare i buffer prima del primo frame reale dalla camera.
  - **Avvio Python Snello & Stato Granulare UI:** flag `-O` / `PYTHONOPTIMIZE=1`, import differito di `requests` (solo se fallback HTTP attivo), stato separato in `MiMOEyeDrawer` (`Mani Pronte` immediato vs caricamento background di Volto/Corpo).

- [x] **V4.12.2. Tracking Mani `hw-eye` a Prova di Bomba (`HandSlotTracker` v2):** `[@HARDWARE @COMMS @LOGIC]`
  - **Zero-Swap Lock & Kalman 2D con `dt` reale:** sostituire la predizione lineare `pos + vel * 0.5` con filtro di Kalman 2D `(x, y, vx, vy)` per ciascuno slot (`Right`/`Left`), gating adattivo proporzionale a velocità + `hand_scale`, e blocco di continuità anti-flip su rotazioni palmo/dorso o mano di taglio (eliminando il flip cieco a `10` frame).
  - **Risoluzione Incroci (Crossover) & Verifica Chiralità 3D:** associare le mani dopo un incrocio usando la continuità del vettore velocità pre-occlusione + controllo normale geometrica del palmo (landmark `0, 5, 17`).
  - **Movimenti Veloci & Motion Blur:** *Ghost Hold* basato su tempo reale (`120–160ms` invece di `max_blip_hold = 2` frame) senza reset prematuro di `OneEuroFilter`, clamping dell'overshoot sul `kinematic_lead`, *ROI Recovery Pass* su crop contrastato attorno alla posizione predetta e negoziazione `60fps` / `MJPG` lato JUCE.
  - **Bordi & Rientro:** *Edge-Zone Guard* (`< 3.5%` dai bordi inibisce i trigger discreti falsi mantenendo `X/Y`), *Exit Memory* per `1.5s` sul punto di uscita e *Border Padding* dinamico (`6–8%`) vicino ai margini per mantenere agganciato il palm detector.

- [x] **V4.12.3. Robustezza Ultra-Low-Latency su Tutti gli Altri Moduli Camera:** `[@HARDWARE @COMMS @LOGIC]`
  - **Volto (`hw-brows`, `hw-eyes`, `hw-smile`, `hw-mustache`, `hw-gest-face`):**
    - *Grace Period anti-flicker (`150ms`):* evitare `fs.reset()` al primo frame perso (`FaceSmootherState`) per non azzerare filtri e trigger durante rotazioni rapide o passaggi della mano davanti al viso.
    - *Calibrazione & Pose-Compensated Thresholds:* baseline adattiva neutra (prime finestre o tasto `Calibra Neutro`) per compensare luce/fisionomia individuale su `brow*`, `smile*`, `baffi*`, più attenuazione dinamica di `eyeBlink` / `gaze` ad alti angoli `head_yaw` / `head_pitch` (evita falsi wink quando l'utente guarda di lato).
    - *Auto-ROI Tracking su Testa:* fallback su crop espanso attorno all'ultimo bounding box volto quando la testa è molto vicina o inclinata.
  - **Corpo (`hw-body`, `hw-gest-body`):**
    - *Anti-Swap Skeleton & Bone-Length Consistency:* mantenere `Base Hip Y` e proporzioni scheletriche con hysteresis sui segmenti visibili (`vis < 0.35` usa decadimento controllato anziché salti) + blocco identità SX/DX su `PoseSmootherState` quando il performer si gira di profilo.
    - *Separazione Z-Scale vs Distanza Camera:* normalizzare `arm_raise`, `squat` e `jump` rispetto a `torso_h` filtrato lentamente (evita falsi `gb_jump` / `gb_squat` se l'utente si avvicina o allontana dalla webcam).
    - *No Alternating Drop su CPU quando serve reattività:* mantenere almeno `Pose` a piena cadenza quando `hw-body` / `hw-gest-body` sono gli unici moduli attivi e ridurre l'alternanza solo in caso di frame budget superato.
  - **Social Multi-Persona (`hw-gest-social`):**
    - *Persistent Person ID Tracker (Hungarian / Kalman su baricentri):* tracciare fino a `3` persone in `all_poses` con ID persistenti tra frame per evitare scambi `P1 ↔ P2` quando due persone si incrociano, si abbracciano (`sc_hug_close`) o una esce temporaneamente.
    - *Contact Velocity Gating:* distinguere un vero `sc_high_five` o `sc_fist_bump` da una semplice vicinanza statica verificando il picco di velocità di avvicinamento pre-contatto + rimbalzo (`cooldown` per coppia di persone).

- [x] **V4.12.4. Nuove Interazioni Umane Intuitive (`hw-gest-hands`, `hw-eye`):** `[@HARDWARE @AUDIO @LOGIC]`
  - **Vero Schiocco di Dita (`g_dx_finger_snap` / `g_sx_finger_snap`):** rilevatore a 2 fasi a bassissima latenza (`< 1ms` dai 21 landmark): (1) pre-carica con pollice (`4`) e medio (`12`) compressi (`dist < 0.28 * hand_scale`), (2) scatto impulsivo con picco di velocità di separazione pollice-medio e medio che colpisce il palmo (`< 120ms`), distinguendolo dal vecchio `g_dx_snap` ("Colpo Aria"). *Edge case:* prevenzione falsi positivi durante chiusura pugno (`fist`) o pinch su indice (`pinches[0]`).
  - **Battimani V2 Espressivo (`g_clap`):** combinare distanza palmi normalizzata con **velocità negativa di avvicinamento** (`d_dist / dt < threshold`) + rimbalzo minimo e stima di **Velocity MIDI/Audio proporzionale** all'energia d'impatto. *Edge case:* mani tenute vicine in preghiera o incrociate non devono re-triggerare continuamente.
  - **Nuove Micro-Interazioni Naturali:**
    - *Sfregamento Mani (`g_hands_rub`):* oscillazione relativa lungo asse palmo-palmo a breve distanza → uscita modulazione continua `mod:rub_energy` (ideale per filtri, granulari, noise/riser).
    - *Manopola / Fader Aereo (`Air Knob` / `Pinch-Drag`):* su `pinch` attivo su indice, tracciamento relativo `ΔY` / rotazione polso con anchor sul punto di presa (zero salto al rilascio, stile potenziometro infinito).
    - *Mani Alzate in Sospensione (`g_hands_up_hold`):* trigger/gate sostenuto per drop live e build-up.

- [x] **V4.12.5. Nuovo Modulo `MiMO Crowd / Spazio & Pubblico` (`hw-crowd-space`) — Live Concerti & Mostre Interattive:** `[@HARDWARE @COMMS @HUB @LOGIC @AUDIO]`
  - **Architettura Ibrida Ultra-Low-Latency (`< 3–6ms` CPU):** invece di far girare `PoseLandmarker` su 20–50 persone (impossibile a 60fps), combinare su frame downscalato (`320×180` o `240×135`):
    1. **Background Subtraction Adattivo + Optical Flow Sparso/Griglia (`Farneback` downscalato o blocco motion vectors):** estrae energia di movimento globale, direzione prevalente (`flow_x`, `flow_y`) e sincronia collettiva ("tutti saltano insieme / onda da sinistra a destra").
    2. **Blob & Centroid Tracker con Kalman (`max 12–16` entità contemporanee):** stima densità del pubblico, posizioni dei visitatori in una mostra e flussi di ingresso/uscita senza dipendere dal riconoscimento facciale (privacy-safe & funzionante anche dall'alto o di spalle).
    3. **Zone Attive (Hotspot / Griglia Spaziale 2×2, 3×2 o Zone Disegnabili):** ogni zona nella stanza/palco funge da pad o fader ambientale indipendente (es. Zona A = Pad Armonico, Zona B = Percussioni, Zona C = Filtro/Riverbero).
  - **Nuovi Pin & Trigger Dedicati (`12_NODI_PIN_E_CONNESSIONI.md`):**
    - *Modulazioni continue (`mod:*`):* `mod:crowd_energy` (energia globale movimento), `mod:crowd_density` (affollamento/presenza `[0..1]`), `mod:flow_x` / `mod:flow_y` (direzione collettiva / onde del pubblico), `mod:sync_coherence` (quanto il pubblico si muove a tempo insieme), `mod:zone_1..4` (livello attività per singola zona della mostra/palco).
    - *Trigger discreti (`trigger:*`):* `trigger:crowd_surge` (esplosione improvvisa di movimento/salto collettivo → drop/crash), `trigger:zone_1..4_enter` (ingresso persona in una zona dell'installazione → avvio accordo/voce/sequenza), `trigger:zone_1..4_pulse` (impulso ritmico proporzionale al movimento nella zona), `trigger:wave_lr` / `trigger:wave_rl` (onda laterale del pubblico).
  - **UX Dedicata (Profilo B — Setup Mode vs Performance Mode):**
    - *Setup Mode (calibrazione stanza/palco):* anteprima camera con overlay a zone colorate draggabili/ridimensionabili, **Maschere di Esclusione** (es. ignorare luci palco lampeggianti, maxischermi LED o tende che si muovono), tasto **`Cattura Sfondo Vuoto`** (per mostre/gallerie) e soglia sensibilità anti-rumore.
    - *Performance Mode (live senza modali bloccanti):* card compatta sul canvas con heatmap live in miniatura delle zone attive, indicatori LED `Z1..Z4`, selettore rapido preset (`Concerto / Pubblico` vs `Mostra / Installazione Spaziale`) e tasto `Freeze/Hold` per bloccare i parametri musicali se il pubblico esce dall'inquadratura.
  - **Edge Case Criticissimi Coperti:**
    - *Luci strobo/LED da concerto che cambiano luminosità in 1 frame:* rilevamento globale `ΔLuma` (se > X% dei pixel cambia luminosità contemporaneamente senza coerenza spaziale di contorno → sopprimi trigger `crowd_surge` e congela aggiornamento background).
    - *Stanza vuota / Nessun visitatore (Mostre):* decadimento morbido verso stato ambiente (`idle`) o mantenimento ultima nota/armonia invece di silenzi o tagli bruschi.
    - *Saturazione in folla fitta:* `crowd_density` e `crowd_energy` usano compressione logaritmica/soft-knee così anche 40 persone che ballano non saturano fisse a `1.0`.

- [x] **V4.12.6. Controlli Luce & Pre-Processing Immagine Live con Slider Utente (`MiMOEyeDrawer`, `MiMOEyeServer`, `mediapipe_worker.py`):** `[@HUB @COMMS @HARDWARE]`
  - **Nuovo Pannello "Luce & Ottica AI" nelle Impostazioni Videocamera (`MiMOEyeDrawer`):**
    - **Switch Modalità:** `Auto Adattivo` (analizza `mean(Y)` e `std(Y)` su thumbnail `64×36` in `< 0.05ms` e interviene solo se serve) vs `Manuale` (controllo diretto da parte del performer/installatore) + **4 Preset Rapidi 1-Click** (`Giorno / Studio`, `Palco Buio`, `Controluce`, `Luci RGB / Club`) + doppio click per reset singolo slider (coerente con `UX_SYSTEM.md`).
    - **Slider Dedicati (Target >= 24px / 44px in full monitor):**
      1. `Luminosità / Gamma Boost` (`0.4 .. 2.4`, eseguito via Lookup Table `uint8[256]` precalcolata in `< 0.2ms`).
      2. `Contrasto Locale (CLAHE)` (`0% .. 100%`, applicato al solo canale `L`/`Y` per estrarre le dita dall'ombra senza bruciare le alte luci).
      3. `Soppressione Rumore Buio (Denoise)` (`0% .. 100%`, attivo solo se > 0 con filtro veloce `bilateral`/`box` o temporale leggero per fermare il jitter ISO).
      4. `Nitidezza Anti-Blur (Sharpen)` (`0% .. 100%`, kernel `3×3` leggero per contorni su movimenti rapidi).
      5. `Neutralizza Luci Colorate (WB / Chroma Clamp)` (`Off` o `0% .. 100%`, ribilanciamento rapido dei canali RGB sotto fari monocromatici da palco).
      6. `Toggle Anteprima Feed AI`: permette di vedere nel monitor esattamente l'immagine processata che "vede" MediaPipe/Crowd (utile in Setup Mode per tarare la stanza) **mantenendo intatto** il feed pulito verso `VisualCameraInput` / `StageOutputs`.
  - **Trasporto Zero-Latenza in Shared Memory:** estendere i byte riservati dell'header SHM (`SHM_HEADER_FMT` `<8I` in `MiMOEyeServer.cpp` e `mediapipe_worker.py`, attualmente usa 6 uint32 su 8) + header HTTP di fallback per passare tutti i parametri luce in `< 0.01ms` senza riavviare il worker.
  - **Edge Case Controlli Luce:**
    - *Zero Overhead quando tutto è a default (`Auto` con luce buona):* bypass al 100% di LUT, CLAHE e denoise (`0.00ms` extra).
    - *Sfarfallio strobo / Auto-Gain che "pompa":* in modalità `Auto`, applicare **Slew-Rate Limiter** (EMA lenta sui parametri Gamma/CLAHE stimati) in modo che un flash di luce di 100ms non faccia oscillare i filtri ad ogni frame.
    - *Over-processing che distrugge il tracking:* clamp di sicurezza su `CLAHE clipLimit` e `Sharpen` affinché l'utente non possa introdurre artefatti/rumore tali da accecare il palm detector, con **Safety Reset** automatico se la confidenza crolla per > 2s dopo un cambio slider manuale.
    - *Separazione Pipeline AI vs Pipeline Visual:* le correzioni spinte di contrasto/sharpen/CLAHE si applicano **solo** alla copia destinata ai modelli AI, mai sull'uscita video artistica per proiettore/stage (`StageOutputs` / `VisualEffectProcessor`).

---

### 🗂️ Backlog Futuro (V5 — Oltre il Feature Freeze dell'Hub)
*Funzionalità rimandate intenzionalmente per mantenere l'Hub snello e focalizzato su stabilizzazione, hardware Rock Pi e test reali:*
- `Clean Gate & De-Esser` (`fx-gate-deesser`) *(copribili nel frattempo tramite VST3 esterni via Guscio MiMO)*.
- Suite Broadcast Mastering (`Master Glue Compressor`, metering `LUFS` Integrato/Momentaneo, `True Peak dBTP`, Correlazione di Fase).
- Sync Esterno & Collaborazione (`Ableton Link`, `MIDI Clock In/Out`, `Virtual MIDI Out`) *(ex V4.11.3, rimandata su richiesta esplicita finché non servirà nei live o con DAW esterne)*.
- Reintroduzione modulo hardware/simulato `M-VAVE FM-1 Synth` (`P.12.4`).

> **🐛 Bug & Stabilizzazione:** i bug residui e le rifiniture di UX emerse dall'uso reale saranno tracciati in un documento separato dedicato.

---

## 📊 Matrice di Auto-Routing Agenti Autonomo

| Tipologia di Task / File Coinvolto | Agenti Responsabili Primari | Regole Architetturali Applicate |
| :--- | :--- | :--- |
| **Canvas, Touchpad, Zoom, Selezione, Disegno** | `[@HUB @STANDARDS]` | Nessun monolite; coordinate in spazio mondo; disegno pastello morbido; 60 FPS lean. |
| **DSP, Sintesi, Filtri ZDF, Oscillatori, Audio Engine** | `[@AUDIO @STANDARDS]` | Zero allocazioni (`new`, `push_back`) e nessun mutex nel callback audio real-time. |
| **Sequencer, Clock, Arpeggiatori, Macchine a Stati** | `[@LOGIC @AUDIO]` | Sync atomico lock-free al buffer audio; trigger deterministici sample-accurate. |
| **Sensori Fisici, Camera 3D, Microfono ADC, Piezo P1** | `[@HARDWARE @COMMS @AUDIO]` | Smoothing dati a 60 FPS; gestione soglie interattive; mapping espressivo continuo. |
| **Cataloghi, Preset, Formati JSON, Undo/Redo, Serializzazione**| `[@DATA @HUB]` | Strutture dati immutabili o snapshot atomici; compatibilità schema V3 -> V4. |
| **Visual, Shader ISF/GLSL, WLED/DMX, Theme Engine & Tab `DESIGN`** | `[@HUB @COMMS @DATA @STANDARDS]` | Binario 3 disaccoppiato dall'audio; 6 colori funzionali protetti + contrasto `>= 4.5:1`; griglia `8px`. |
| **Trasporto Globale, Song Map, Mixing, Mastering & Export** | `[@AUDIO @LOGIC @DATA @HUB]` | Sync sample-accurate, ThreadedWriter lock-free per REC/Export, Base/Esperto progressivo, zero rotture su canvas. |
| **Nuovi File, Refactoring, Header, Nomenclatura** | `[@STANDARDS @HUB]` | File sotto 1000 righe; 4 Pilastri (`Models`, `Core`, `Interaction`, `Components`). |
