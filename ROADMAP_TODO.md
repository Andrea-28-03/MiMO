# MiMO Hub — Roadmap Operativa & Taskboard delle Funzionalità (V3)

> **Tracker Ufficiale di Avanzamento, Routing Architetturale & Sound Design**
>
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
  - Controlli per ciascun anello: numero di divisioni/step, offset di fase, nota/pitch e trigger.
  - Uscite trigger indipendenti per ciascun anello poliritmico.
- [x] **12.3.2. Drum Sequencer a Griglia:** `[@LOGIC @HUB]`
  - Sequencer dedicato a passi per grancassa, rullante, clap e hi-hat con controllo velocity per step.
- [x] **12.3.3. Note Canvas / Piano Roll Libero:** `[@LOGIC @HUB]`
  - Modulo con canvas a note per disegnare melodie e pattern liberi.

---

## 📊 Matrice di Auto-Routing Agenti Autonomo

| Tipologia di Task / File Coinvolto | Agenti Responsabili Primari | Regole Architetturali Applicate |
| :--- | :--- | :--- |
| **Canvas, Touchpad, Zoom, Selezione, Disegno** | `[@HUB @STANDARDS]` | Nessun monolite; coordinate in spazio mondo; disegno pastello morbido; 60 FPS lean. |
| **DSP, Sintesi, Filtri ZDF, Oscillatori, Audio Engine** | `[@AUDIO @STANDARDS]` | Zero allocazioni (`new`, `push_back`) e nessun mutex nel callback audio real-time. |
| **Sequencer, Clock, Arpeggiatori, Macchine a Stati** | `[@LOGIC @AUDIO]` | Sync atomico lock-free al buffer audio; trigger deterministici sample-accurate. |
| **Sensori Fisici, Camera 3D, Microfono ADC, Piezo P1** | `[@HARDWARE @COMMS @AUDIO]` | Smoothing dati a 60 FPS; gestione soglie interattive; mapping espressivo continuo. |
| **Cataloghi, Preset, Formati JSON, Undo/Redo, Serializzazione**| `[@DATA @HUB]` | Strutture dati immutabili o snapshot atomici; compatibilità schema V3. |
| **Nuovi File, Refactoring, Header, Nomenclatura** | `[@STANDARDS @HUB]` | File sotto 1000 righe; 4 Pilastri (`Models`, `Core`, `Interaction`, `Components`). |
