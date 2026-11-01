# 01_CATALOGO_MODULI_DSP: Registro & Roadmap Ufficiale dei Moduli MiMO Hub (V3 - Modular DAW & Sub-Canvas)

Questo documento costituisce il **Registro Ufficiale e Definitivo dei Moduli (Strumenti, Voci Discrete, Effetti, Modulatori, Utility e Componenti Micro-DSP)** dell'ecosistema **MiMO Hub & Micro-DAW**.

---

## 0. I 5 Standard Architetturali Obbligatori per Ogni Modulo (V3)

A seguito della modularizzazione di MiMO Hub, ogni modulo dell'ecosistema deve soddisfare 5 requisiti inderogabili:

1. **Volume di Uscita e Mix Dry/Wet Reali su Ogni Effetto:**
   - Nessun effetto può essere inserito senza una manopola di **Mix Dry/Wet (0 - 100%)** e un controllo di **Output Level (+/- 12 dB)**.
   - Il volume agisce direttamente sul buffer audio del nodo (`NodeAudioProcessor`).
2. **Interruttore Power / Bypass con LED Luminoso:**
   - Ogni scheda sul Canvas dispone di un interruttore rapido PWR/BYP. Quando è disattivato, il segnale audio attraversa il nodo intatto con 0% di consumo CPU e il LED del card si spegne.
3. **Mini VU-Meter / Feedback di Segnale Reale a 60 FPS:**
   - Ogni nodo espone un valore atomico `realtimePeak` letto dal processore audio a 60 Hz. L'interfaccia disegna una barretta LED luminosa sul card: l'utente vede con gli occhi dove scorre il suono.
4. **Architettura a Grafo Audio Dinamico (Nessuna Catena Hardcoded):**
   - I suoni non passano dentro catene fisse globali. Ogni nodo sul canvas corrisponde a un'istanza autonoma derivata da `mimo::audio::NodeAudioProcessor`. I cavi audio deviano e sommano i singoli buffer in modo discreto e isolato.
5. **Supporto Sub-Canvas (Doppio Click / TAB) & Macro Preset:**
   - Ogni modulo complesso può essere aperto nel Sub-Canvas per ispezionare, personalizzare o ricablare i suoi micro-componenti interni (oscillatori, filtri ZDF, inviluppi, delay), con pulsanti di testata per `[Salva]`, `[Salva Copia]` e `[Ripristina Preset Originario]`.
6. **Nomenclatura Professionale Standard & Sottotitoli Intuitivi:**
   - Ciascun elemento presenta una **tripla identità strutturata**:
     1. *Nome Standard di Settore:* Termine universale riconosciuto in qualsiasi DAW o sintetizzatore professionale (Ableton, Logic, Bitwig, Roland, Moog, Eurorack) per non disorientare mai chi produce (es. *808 Sub Kick*, *Analog Snare*, *Hi-Hat*, *PolyBLEP VA Synth*, *Tape Looper*, *Step Sequencer*, *Chord Machine*, *ZDF SVF*, *Moog Ladder 24dB*, *Tape Echo*, *FDN Reverb*).
     2. *Sottotitolo Simpatico & Intuitivo:* Descrizione amichevole e immediata nello stile flat pastello di MiMO (es. *"Grancassa profonda da club"*, *"Rullante vintage con cordiera"*, *"Registratore a bobine continuo"*).
     3. *Tag di Ricerca & Sinonimi:* Chi cerca "Cassa", "Kick" o "808", oppure "Filtro", "SVF" o "Ladder", trova sempre al primo colpo il modulo corrispondente.

---

## Indice Generale

1. [Categoria 1: Percussioni & Batteria (Kit Unificato & Voci Discrete)](#categoria-1-percussioni--batteria-kit-unificato--voci-discrete)
2. [Categoria 2: Sintetizzatori & Sintesi Elettronica](#categoria-2-sintetizzatori--sintesi-elettronica)
3. [Categoria 3: Strumenti Acustici & Modellazione Fisica (Physical Modeling)](#categoria-3-strumenti-acustici--modellazione-fisica-physical-modeling)
4. [Categoria 4: Modulo Core "Traccia / Canzone / Pattern" (Track Node)](#categoria-4-modulo-core-traccia--canzone--pattern-track-node)
5. [Categoria 5: Effetti & Filtri di Studio (Essential FX)](#categoria-5-effetti--filtri-di-studio-essential-fx)
6. [Categoria 6: Suite Creativa di Utility & Controllo (Composizione, Tape Looper & Sync)](#categoria-6-suite-creativa-di-utility--controllo-composizione-tape-looper--sync)
7. [Categoria 7: Palette Componenti Elementari Micro-DSP per il Sub-Canvas](#categoria-7-palette-componenti-elementari-micro-dsp-per-il-sub-canvas)
8. [Matrice di Stato e Avanzamento Completa](#matrice-di-stato-e-avanzamento-completa)

---

## Categoria 1: Percussioni & Batteria (Kit Unificato & Voci Discrete)

La sezione Percussioni è strutturata in due modalità complementari:
- **Kit Multi-Voce Integrato:** Un singolo modulo compatto a 4-8 voci, ideale da collegare a monte con un solo cavo al modulo Hardware (ad es. per pilotare tutte le dita rilevate dalla Videocamera 3D o i 5 pad piezo del Modulo Batteria P1).
- **Voci Discrete Pre-configurate (Tendina Espandibile):** Singoli moduli percussivi autonomi trascinabili individualmente sul canvas, ciascuno con macro dedicate al sound design specifico.

---

### 1.1 Kit Percussivo Multi-Voce Unificato (`ins-drum-analog`)
- **Destinazione d'Uso:** Modulo Batteria Piezo P1, Camera 3D Eye, dita della mano, drum machine all-in-one.
- **Colore Flat Pastello:** `MiMOLookAndFeel::crayonCherry` (Rosso Ciliegia Pastello)
- **Caratteristiche Sonore:** 4 voci polifoniche indipendenti (Kick, Snare, Closed Hat, Rimshot) con risonatori analogici modellati.
- **Controlli Frontali Macro:** `Volume Master`, `Pitch Accordo`, `Decay Globale`, `Snap/Transient`
- **Prese Jack I/O:** `trigger:in` (polifonico / velocity sensibile), `audio:out` (Stereo), `param:pitch`, `param:decay`
- **Riferimenti Bibliografici:** Émilie Gillet / Mutable Instruments Plaits (`analog_bass_drum.cc`, `analog_snare_drum.cc`).

---

### 1.2 Voci Singole Discrete (Tendina Espandibile nella Sidebar)

#### 1.2.1 Analog Sub Kick 808 (`drum-voice-kick808`)
- **Timbro:** Grancassa elettronica profonda con discesa di pitch esponenziale rapida (da 160 Hz a 42 Hz) e saturazione $\tanh$.
- **Controlli Macro:** `Sub Pitch` (30 - 90 Hz), `Sweep Time` (5 - 80 ms), `Decay/Sustain` (0.1 - 2.5 s), `Tape Drive` (0 - 100%)
- **Prese I/O:** `trigger:in`, `audio:out`, `cv:pitch`, `cv:decay`
- **Riferimenti:** Will C. Pirkle ("Designing Audio Effect Plugins in C++", Cap. 8: Analog Kick Models).

#### 1.2.2 Acoustic Punch Kick (`drum-voice-kick-acoustic`)
- **Timbro:** Grancassa acustica punchy con beater transient click ad alta definizione e risonanza della cassa armonica.
- **Controlli Macro:** `Beater Click` (0 - 100%), `Body Weight` (45 - 120 Hz), `Damping` (0.05 - 0.8 s), `Output Vol`
- **Prese I/O:** `trigger:in`, `audio:out`, `cv:decay`
- **Riferimenti:** Julius O. Smith III ("Physical Audio Signal Processing", Membrane Vibration & Strike Modeling).

#### 1.2.3 Analog Snare & Rimshot (`drum-voice-snare`)
- **Timbro:** Doppio oscillatore a ponte T per il corpo intonato + generatore di rumore bianco filtrato passa-banda per la cordiera.
- **Controlli Macro:** `Tone/Tune` (120 - 350 Hz), `Snappy/Noise` (0 - 100%), `Decay Snare` (0.05 - 1.2 s), `Rimshot Click`
- **Prese I/O:** `trigger:in`, `audio:out`, `cv:snappy`, `cv:decay`
- **Riferimenti:** Roland TR-808/909 circuit topology analysis.

#### 1.2.4 Stereo Analog Clap (`drum-voice-clap`)
- **Timbro:** Raffica di 3 micro-impulsi disassati temporalmente (multitap burst envelope) seguiti da una coda di rumore riverberata stereofonica.
- **Controlli Macro:** `Spread/Width` (Mono - Stereo Wide), `Burst Count` (2 - 5 colpi), `Tone HF` (filtro passa-alto), `Tail Decay`
- **Prese I/O:** `trigger:in`, `audio:out`, `cv:decay`
- **Riferimenti:** Udo Zölzer ("DAFX", Micro-delay transient bursts).

#### 1.2.5 Hi-Hat Analogico Chiuso & Aperto (`drum-voice-hihat`)
- **Timbro:** Banco di 6 oscillatori ad onda quadra disarmonici (modello metallico 808) processati da filtro passa-alto a 8 kHz, con choke group esclusivo tra aperto e chiuso.
- **Controlli Macro:** `Open Decay` (0.1 - 1.8 s), `Closed Decay` (0.02 - 0.15 s), `Metallic Color` (filtro passa-banda), `Choke Toggle`
- **Prese I/O:** `trig:closed`, `trig:open`, `audio:out`, `cv:color`
- **Riferimenti:** Vadim Zavalishin ("The Art of VA Filter Design", Multimode Hat Filtering).

#### 1.2.6 Analog Toms (Floor, Mid, Hi) (`drum-voice-tom`)
- **Timbro:** Oscillatore sinusoidale a ponte T risonante con modulazione esponenziale di pitch e saturazione calda.
- **Controlli Macro:** `Tune` (60 - 300 Hz), `Pitch Drop Depth` (0 - 100%), `Resonance/Damping` (0.1 - 1.5 s), `Drive`
- **Prese I/O:** `trigger:in`, `audio:out`, `cv:pitch`
- **Riferimenti:** Pirkle & Smith.

#### 1.2.7 Metallic Cymbal & Crash (`drum-voice-cymbal`)
- **Timbro:** Resonator a pettine multi-feedback incrociato su generatore di rumore metallico, per piatti scintillanti e crash realistici.
- **Controlli Macro:** `Size/Pitch`, `Shimmer/Highs`, `Decay` (0.5 - 6.0 s), `Choke/Mute`
- **Prese I/O:** `trigger:in`, `audio:out`, `cv:decay`
- **Riferimenti:** Julius O. Smith III (Modal Plate Synthesis).

#### 1.2.8 Percussioni Etniche / Shaker & Woodblock (`drum-voice-woodshaker`)
- **Timbro:** Modello stocastico a particelle per shaker/maracas e modello a barra legnosa risonante per woodblock/clave.
- **Controlli Macro:** `Wood Tune` (300 - 1800 Hz), `Shaker Damping`, `Particle Density`, `Output Vol`
- **Prese I/O:** `trigger:in`, `audio:out`, `cv:pitch`
- **Riferimenti:** Perry Cook (PhISEM - Physically Informed Stochastic Event Modeling).

---

## Categoria 2: Sintetizzatori & Sintesi Elettronica

### 2.1 Virtual Analog Lead & Sub-Bass (`ins-synth-va`)
- **Timbro:** Sintesi sottrattiva ad alte prestazioni con oscillatori a banda limitata PolyBLEP (Saw, Pulse/PWM, Sub-Oscillator).
- **Filtro:** Ladder a 4 poli a retroazione zero-delay (ZDF) con risonanza auto-oscillante compensata in ampiezza.
- **Controlli Macro:** `Volume`, `Cutoff` (20 - 18000 Hz), `Resonance` (0 - 95%), `Envelope Amount`, `Decay/Release`
- **Prese I/O:** `trigger:in`, `audio:out`, `cv:pitch`, `cv:cutoff`, `cv:pwm`
- **Riferimenti:** Will C. Pirkle ("Designing Audio Effect Plugins in C++", Cap. 5: PolyBLEP Oscillators).

---

### 2.2 Theremin 3D Gestuale a Scala Spaziale (`ins-theremin-3d`)
- **Timbro:** Generatore sinusoidale/triangolare continuo per controllo spaziale tramite videocamera 3D o smartphone.
- **Funzionalità Speciale:** Quantizzatore di scala integrato con portamento continuo (glide) e vibrato espressivo.
- **Controlli Macro:** `Volume`, `Scala Tonale` (Pentatonica, Minore Naturale, Maggiore, Dorica, Blues, Cromatica), `Glide Speed` (0 - 400 ms), `Vibrato Depth`
- **Prese I/O:** `mod:x` (Pitch), `mod:y` (Timbro/Cutoff), `mod:z` (Dinamica/Volume), `audio:out`
- **Riferimenti:** Udo Zölzer ("DAFX", Cap. 3: Heterodyne Oscillator Synthesis).

---

### 2.3 Wavetable Morph Synth (`ins-synth-wavetable`)
- **Timbro:** Scorrimento morbido tra forme d'onda complesse (Vocal Formants, Metallic Bells, Warm Brass, Digital Chill).
- **Controlli Macro:** `Wavetable Position` (0 - 100%), `Interpolation Smoothness`, `Filter Cutoff`, `Sub Octave Level`
- **Prese I/O:** `trigger:in`, `audio:out`, `cv:morph`, `cv:pitch`
- **Riferimenti:** Paul Doornbusch / Émilie Gillet.

---

## Categoria 3: Strumenti Acustici & Modellazione Fisica (Physical Modeling)

### 3.1 Kalimba & Acoustic Pluck (`ins-karplus-pluck`)
- **Timbro:** Modello a guida d'onda digitale Karplus-Strong per corde pizzicate e lamelle metalliche della kalimba africana.
- **Reattività:** Smorzamento variabile in base alla velocity: tocco dolce = suono scuro e felpato; tocco forte = scintillio metallico.
- **Controlli Macro:** `Volume`, `Brilliance` (smorzamento HF), `Body Damping` (0.1 - 4.5 s), `Tono Accordo`
- **Prese I/O:** `trigger:in`, `audio:in` (eccitazione esterna tramite microfono o voce!), `audio:out`, `cv:pitch`, `cv:damp`
- **Riferimenti:** Julius O. Smith III ("Physical Audio Signal Processing", Digital Waveguide Strings).

---

### 3.2 Warm Felt Piano (`ins-felt-piano`)
- **Timbro:** Pianoforte verticale a martelletto con feltro smorzatore denso per sonorità intime, calde e cinematiche.
- **Controlli Macro:** `Volume`, `Felt Hardness` (0 - 100%), `Room Resonance` (0 - 100%), `Sustain Time`
- **Prese I/O:** `trigger:in`, `audio:out`, `cv:pitch`, `cv:sustain`
- **Riferimenti:** Physical soundboard modeling.

---

### 3.3 Carillon a Manovella / Music Box (`ins-carillon-box`)
- **Timbro:** Lamelle metalliche accordate pizzicate da un cilindro a punte, con decadimento cristallino e riverbero del cofanetto in legno.
- **Controlli Macro:** `Volume`, `Box Warmth`, `Decay Shimmer`, `Tune`
- **Prese I/O:** `trigger:in`, `audio:out`, `cv:pitch`
- **Riferimenti:** Resonant comb beam physical synthesis.

---

## Categoria 4: Modulo Core "Traccia / Canzone / Pattern" (Track Node)

### 4.1 Modulo Traccia / Arrangiatore Canzone (`NodeType::TrackNode` / `track-node`)
- **Destinazione d'Uso:** Il "cuore" software per la composizione, la creazione di pattern e l'arrangiamento modulare di interi brani musicali.
- **Colore Flat Pastello:** `MiMOLookAndFeel::crayonSage` (Verde Salvia Pastello) con bordo accentuato.
- **Caratteristiche Funzionali:**
  1. **Nome Personalizzabile:** Doppio click sul titolo per rinominare la traccia (es. *"Intro Beat"*, *"Basso Funk"*, *"Melodia Strofa"*, *"Traccia Vocale"*).
  2. **Routing Diretto verso il Master MiMO:** Dispone di presa di uscita audio stereo con controllo di Volume (0 - 150%), VU-meter a 60 FPS e pulsanti `MUTE` (M) e `SOLO` (S).
  3. **Presa di Alloggiamento Strumenti ed Effetti:** Come per i moduli hardware fisici, la Traccia dispone di una presa di uscita strumenti/controlli a cui collegare uno o più strumenti sonori ed effetti in cascata.
  4. **Porte di Controllo per la Composizione:**
     - `clock:in`: Riceve il tempo dal Master Clock o da un LFO per quantizzare le azioni.
     - `pattern:trig`: Riceve impulsi ritmici da Step Sequencer, Arpeggiatori o Tape Looper.
     - `cv:pitch`: Riceve linee melodiche quantizzate.
     - `gate:in`: Regola la durata e articolazione delle note.
  5. **Selettore Modalità Traccia:** *Trigger Loop*, *One-Shot Section*, *Continuous Live Thru*.
- **Prese Jack I/O:**
  - Ingressi: `clock:in`, `trig:in`, `cv:pitch`, `gate:in`, `audio:in` (per registrazioni audio esterne)
  - Uscite: `instrument:out` (pilotaggio catena sonora), `audio:master` (uscita stereo verso il master bus)

---

## Categoria 5: Effetti & Filtri di Studio (Essential FX)

Tutti gli effetti soddisfano al 100% lo Standard V3 (Dry/Wet, Output Gain, Power/Bypass reale e VU-Meter).

### 5.1 Filtro Naif ZDF SVF Stereo (`fx-filtro-svf`)
- **Topologia:** Filtro a Stato Variabile con Trasformata che Preserva la Topologia (TPT) e Retroazione a Ritardo Zero (ZDF).
- **Modalità:** Passa-Basso (LP 12dB), Passa-Banda (BP 6dB), Passa-Alto (HP 12dB), Notch.
- **Controlli:** `Cutoff` (20 - 20000 Hz), `Risonanza Q` (0.5 - 15 con limitatore morbido), `Mix Dry/Wet` (0 - 100%), `Output Gain`
- **Prese I/O:** `audio:in`, `audio:out`, `cv:cutoff`, `cv:res`
- **Riferimenti:** Vadim Zavalishin ("The Art of VA Filter Design", Cap. 4).

---

### 5.2 Moog Transistor Ladder 24dB (`fx-moog-ladder`)
- **Topologia:** Modello analogico a 4 stadi con transistor saturanti a risposta iperbolica ($\tanh$), calore analogico leggendario e auto-oscillazione pura.
- **Controlli:** `Cutoff` (15 - 16000 Hz), `Resonance` (0 - 100%), `Transistor Drive` (0 - 24 dB), `Mix Dry/Wet`, `Output Gain`
- **Prese I/O:** `audio:in`, `audio:out`, `cv:cutoff`, `cv:drive`
- **Riferimenti:** Zavalishin & Pirkle.

---

### 5.3 Eco a Nastro Ping-Pong con Wow & Flutter (`fx-eco-nastro`)
- **Topologia:** Linea di ritardo frazionaria ricorsiva stereo con modulazione lenta di velocità motore (wow/flutter) e de-enfasi progressiva sulle alte ad ogni ciclo.
- **Controlli:** `Tempo Delay` (20 - 1500 ms o sync in battiti), `Feedback` (0 - 110% con saturazione), `Tape Age/Damp`, `Ping-Pong Toggle`, `Mix`, `Output Gain`
- **Prese I/O:** `audio:in`, `audio:out`, `cv:time`, `cv:feedback`
- **Riferimenti:** Udo Zölzer ("DAFX", Cap. 2).

---

### 5.4 Riverbero d'Ambiente Lush FDN (`fx-riverbero-fdn`)
- **Topologia:** Feedback Delay Network a 8 linee di ritardo mutualmente prime con matrice ortogonale di Hadamard e assorbimento dell'aria secondo Sabine.
- **Controlli:** `Room Size` (1 - 100 m²), `Decay Time` (0.2 - 12.0 s), `Air Damping HF`, `Stereo Spread`, `Mix`, `Output Gain`
- **Prese I/O:** `audio:in`, `audio:out`, `cv:decay`, `cv:mix`
- **Riferimenti:** Julius O. Smith III ("Physical Audio Signal Processing", Section: FDN Reverberation).

---

### 5.5 Saturatore a Nastro & Valvola Pastello (`fx-saturazione-soft`)
- **Topologia:** Waveshaping asimmetrico sigmoidale con generazione progressiva di 2ª e 3ª armonica, filtro passa-alto DC-blocker e compensazione dinamica di volume.
- **Controlli:** `Drive Tube/Tape` (0 - 36 dB), `Calore Timbrico/Tone` (400 - 12000 Hz), `Asimmetria`, `Mix Dry/Wet`, `Output Gain`
- **Prese I/O:** `audio:in`, `audio:out`, `cv:drive`
- **Riferimenti:** Udo Zölzer ("DAFX", Cap. 4: Nonlinear Processing).

---

### 5.6 Chorus & Vibrato Analogico BBD (`fx-chorus-bbd`)
- **Topologia:** Emulazione di linea a secchielli analogici Bucket-Brigade Device (MN3007) con 2 linee sfasate a 90° e LFO sinusoidale morbido.
- **Controlli:** `Rate` (0.1 - 8.0 Hz), `Depth` (0 - 100%), `Feedback/Flange`, `Mix Dry/Wet`, `Output Gain`
- **Prese I/O:** `audio:in`, `audio:out`, `cv:rate`, `cv:depth`
- **Riferimenti:** Pirkle & DAFX.

---

### 5.7 Transient Shaper & Punch Expander (`fx-transient-shaper`)
- **Topologia:** Doppio rivelatore di inviluppo differenziale (veloce per attacco, lento per sustain) per scolpire colpi di batteria o arpeggi.
- **Controlli:** `Attack Boost/Cut` (-100 .. +100%), `Sustain Length` (-100 .. +100%), `Clipper Limit`, `Output Gain`
- **Prese I/O:** `audio:in`, `audio:out`, `cv:attack`

---

## Categoria 6: Suite Creativa di Utility & Controllo (Composizione, Tape Looper & Sync)

### 6.1 Tape Looper Fisico & Animato a Bobine (Reel-to-Reel) (`util-tape-looper`)
- **Destinazione d'Uso:** Registratore a nastro analogico interattivo per creare loop sonori dal vivo, sovraincisioni infinite e modulazioni organiche.
- **Colore Flat Pastello:** `MiMOLookAndFeel::crayonOchre` (Giallo Ocra / Legno Pastello)
- **Rappresentazione Visiva Scheuomorfa sul Card:**
  - Due bobine aperte (reels) stilizzate con 3 fori a triangolo che ruotano realisticamente su perni cromati.
  - Il nastro si trasferisce dinamicamente: durante il Play la bobina sinistra si svuota mentre quella destra si riempie.
  - Quando si arresta la riproduzione, le bobine rallentano gradualmente per attrito inerziale realistico.
- **Pulsanti Fisici Vintage Operativi:**
  1. `REC` (LED Rosso brillante): cattura l'audio in ingresso nel buffer circolare.
  2. `PLAY` (LED Verde): riproduce il nastro registrato in loop continuo.
  3. `OVERDUB` (LED Arancio): sovraincisione continua Sound-on-Sound con controllo `Aging/Degrado` del nastro precedente.
  4. `REVERSE` (LED Giallo): inverte all'istante il senso di scorrimento del nastro e la rotazione grafica delle bobine!
  5. `HALF-SPEED / 1/2X`: dimezza la velocità del nastro, abbassando il pitch di esattamente 1 ottava stile vintage tape recorder.
  6. `STOP`: arresta dolcemente il nastro.
- **Interazione Gestuale Tattile:** L'utente può cliccare e trascinare direttamente con il mouse sulla bobina per frenarla o accelerarla manualmente (effetto tape stall / vinile graffiato).
- **Prese Jack I/O:** `audio:in` (Stereo), `audio:out` (Stereo), `trigger:rec`, `trigger:play`, `trigger:reverse`, `mod:speed`

---

### 6.2 Step Sequencer 8/16 a Passi (`util-step-sequencer`)
- **Destinazione d'Uso:** Generazione di sequenze ritmiche e melodiche per pilotare le tracce, i synth e i moduli percussivi.
- **Colore Flat Pastello:** `MiMOLookAndFeel::crayonMint` (Menta Pastello)
- **Interfaccia sul Card:**
  - Griglia a 8 o 16 passi con LED ad avanzamento musicale.
  - Per ogni passo: mini slider pastello verticale per il **Pitch** (quantizzato alla scala attiva) e mini switch/slider per la **Velocity / Mute**.
- **Controlli Macro:** `Numero Passi` (1 - 16), `Swing/Shuffle` (0 - 75%), `Gate Length` (10 - 100%), `Divisione Metrica` (1/4, 1/8, 1/16, triplette).
- **Prese Jack I/O:** `clock:in`, `reset:in`, `cv:pitch`, `gate:out`, `accent:out`

---

### 6.3 Arpeggiatore Espressivo (`util-arpeggiator`)
- **Destinazione d'Uso:** Trasforma note continue o accordi in arpeggi scintillanti e dinamici.
- **Colore Flat Pastello:** `MiMOLookAndFeel::crayonCyan` (Ciano Pastello)
- **Modalità di Riproduzione:** `Up`, `Down`, `Up/Down`, `Random Walk`, `Chord Repeat`, `Octave Climb` (1, 2 o 3 ottave).
- **Controlli Macro:** `Rate / Divisione` (1/4 .. 1/32T), `Gate Length`, `Shuffle`, `Latch / Hold`
- **Prese Jack I/O:** `note:in`, `clock:in`, `cv:pitch`, `gate:out`

---

### 6.4 Chord Machine / Generatore di Accordi (`util-chord-generator`)
- **Destinazione d'Uso:** Converte una singola nota in ingresso (da microfono vocale, theremin o sequencer) in un accordo polifonico completo a 3 o 4 voci.
- **Colore Flat Pastello:** `MiMOLookAndFeel::crayonLilac` (Lilla Pastello)
- **Tipi di Accordo Selezionabili:** Triade Maggiore, Minore, Quinta vuota (Power chord), Settime (Maj7, Min7, Dom7), Sospesi (Sus2, Sus4), Voicing jazzistici (Drop-2).
- **Controlli Macro:** `Tipo Accordo`, `Inversione` (Fondamentale, 1ª, 2ª), `Spread Stereo`, `Strum Delay` (arpettatura chitarristica dei tasti).
- **Prese Jack I/O:** `cv:root_in`, `cv:chord_out` (multi-pitch V/Oct), `gate:in`, `gate:out`

---

### 6.5 Master Clock & Tap Tempo Centralizzato (`util-master-clock`)
- **Destinazione d'Uso:** Metronomo di riferimento per sincronizzare l'intero canvas MiMO a un tempo musicale univoco.
- **Colore Flat Pastello:** `MiMOLookAndFeel::crayonPeach` (Pesca Pastello)
- **Controlli Frontali:** Display LCD BPM (40 - 240 BPM), manopola fine, e pulsante **TAP TEMPO** ad alta precisione.
- **Prese Jack I/O:**
  - `clock:1x` (impulso ogni quarto / battito)
  - `clock:2x` (impulso ogni ottavo)
  - `clock:4x` (impulso ogni sedicesimo)
  - `trig:reset` (impulso all'avvio della prima battuta)

---

### 6.6 LFO Multi-Forma con Uscita Trigger Fine Ciclo (`util-lfo-multi`)
- **Destinazione d'Uso:** Oscillatore a bassa frequenza per modulare filtri, panning, volume o scatenare eventi ritmici periodici.
- **Colore Flat Pastello:** `MiMOLookAndFeel::crayonSage` (Verde Salvia)
- **Forme d'Onda:** Sinusoide, Triangolare, Dente di sega ascendente, Rampa discendente, Quadra, Sample & Hold (Random Walk).
- **Controlli Macro:** `Frequenza Rate` (0.05 Hz - 30 Hz o sync metrico), `Forma Onda`, `Offset / Simmetria`, `Profondità Depth`
- **Prese Jack I/O:**
  - `mod:out`: Tensione di modulazione continua (bipolare -1..+1 o unipolare 0..1).
  - **`trig:eoc` (End-of-Cycle Pulse):** **Nuova uscita richiesta!** Emette un netto impulso di trigger ogni volta che l'LFO completa un ciclo a 360°, perfetto per far avanzare un sequencer o triggherare una percussione al termine dell'onda!

---

### 6.7 Smart Scale Lock (Quantizzatore Musicale) (`ut-scale-lock`)
- **Destinazione d'Uso:** Converte qualsiasi coordinata continua della mano o tensione analogica in frequenze perfettamente intonate alla scala selezionata.
- **Colore Flat Pastello:** `MiMOLookAndFeel::crayonMint` (Menta Pastello)
- **Scale Supportate:** Pentatonica Maggiore, Pentatonica Minore, Blues, Dorica, Frigia, Lidia, Misolidia, Minore Naturale, Maggiore, Cromatica.
- **Controlli Macro:** `Tonica Fondamentale` (Do .. Si), `Modo Scala`, `Estensione Ottave` (1 - 4)
- **Prese Jack I/O:** `mod:in`, `mod:out` (quantizzato V/Oct)

---

### 6.8 Dynamic Envelope Follower & Vocoder Detector (`mod-env-follower`)
- **Destinazione d'Uso:** Estrae l'ampiezza dinamica e/o il pitch dalla voce del microfono o da uno strumento acustico per modulare qualsiasi parametro del canvas.
- **Colore Flat Pastello:** `MiMOLookAndFeel::crayonOchre` (Ocra Pastello)
- **Controlli Macro:** `Attack Time` (1 - 50 ms), `Release Time` (10 - 800 ms), `Sensitivity Gain`, `Invert Polarità`
- **Prese Jack I/O:** `audio:in`, `mod:env_out`, `cv:pitch_track`

---

## Categoria 7: Palette Componenti Elementari Micro-DSP per il Sub-Canvas

Quando l'utente preme **TAB** o fa **doppio click** su uno strumento o effetto, si apre la vista interna **Sub-Canvas**. Sulla destra compare il pannello palette con i seguenti blocchi elementari drag-and-drop:

### 7.1 Gruppo Oscillatori & Sorgenti (Sources)
- **`sub-osc-sine`**: Oscillatore sinusoidale a bassa distorsione.
- **`sub-osc-polyblep-saw`**: Dente di sega anti-aliased con algoritmo PolyBLEP.
- **`sub-osc-polyblep-pulse`**: Onda quadra con larghezza d'impulso variabile (PWM).
- **`sub-osc-triangle`**: Triangolo integrato a limitazione di banda.
- **`sub-gen-white-noise`**: Generatore di rumore bianco uniforme per transitori e percussioni.
- **`sub-gen-pink-noise`**: Generatore di rumore rosa a caduta di 3 dB/ottava (modello Voss-McCartney).

### 7.2 Gruppo Filtri & Resonators (Filters)
- **`sub-flt-svf-12db`**: Filtro a stato variabile ZDF (uscite simultanee Lowpass, Bandpass, Highpass, Notch).
- **`sub-flt-moog-stage`**: Singolo polo ladder con non-linearità a transistor $\tanh$.
- **`sub-flt-formant-vowel`**: Risonatore a doppia formante per simulazione cavità vocale.
- **`sub-flt-comb-resonator`**: Filtro a pettine a ritardo per modelli a corda o cassa armonica.

### 7.3 Gruppo Inviluppi & Dinamica (Envelopes & Dynamics)
- **`sub-env-adsr`**: Generatore di inviluppo analog-modeled con curve esponenziali (Attack, Decay, Sustain, Release).
- **`sub-env-decay`**: Inviluppo rapido esponenziale di decadimento a un solo stadio per percussioni.
- **`sub-amp-vca`**: Amplificatore controllato in tensione (risposta lineare o logaritmica).
- **`sub-shaper-softclip`**: Waveshaper sigmoidale a saturazione morbida simmetrica o asimmetrica.

### 7.4 Gruppo Ritardo, Modulazione & Tempo (Time & Mod)
- **`sub-delay-fractional`**: Linea di ritardo frazionaria con interpolazione hermite a 4 punti.
- **`sub-diffuser-allpass`**: Filtro all-pass per diffusione di fase e riverbero.
- **`sub-lfo-micro`**: Oscillatore di modulazione compatto con forme d'onda base.
- **`sub-smooth-onepole`**: Filtro passabasso a 1 polo per eliminare scatti e rumore dai dati di controllo.

### 7.5 Gruppo Matematica, Logica & CV (Math & Logic)
- **`sub-math-mixer-2ch`**: Sommatore a 2 ingressi con attenuazione e inversione di fase.
- **`sub-math-mixer-4ch`**: Sommatore a 4 ingressi con gain individuali.
- **`sub-cv-attenuverter`**: Scala e inverte la polarità del segnale di controllo (-1.0 .. +1.0).
- **`sub-logic-comparator`**: Confronta due segnali e genera un trigger/gate quando supera la soglia.
- **`sub-logic-sh`**: Sample & Hold con trigger di clock.

---

## Matrice di Stato e Avanzamento Completa

| Modulo ID | Nome Modulo | Categoria | Volume & Mix | Sub-Canvas | Stato Attuale |
| :--- | :--- | :---: | :---: | :---: | :---: |
| `ins-drum-analog` | Kit Percussivo Unificato | Percussioni | ✅ Output Vol | ✅ Supportato | `[✅ Completato V2]` |
| `drum-voice-kick808` | Analog Sub Kick 808 | Percussioni (Singola) | ✅ Vol + Drive | ✅ Micro-DSP | `[🚀 In Integrazione V3]` |
| `drum-voice-kick-acoustic` | Acoustic Punch Kick | Percussioni (Singola) | ✅ Vol + Punch | ✅ Micro-DSP | `[🚀 In Integrazione V3]` |
| `drum-voice-snare` | Analog Snare & Rimshot | Percussioni (Singola) | ✅ Vol + Snappy| ✅ Micro-DSP | `[🚀 In Integrazione V3]` |
| `drum-voice-clap` | Stereo Analog Clap | Percussioni (Singola) | ✅ Vol + Width | ✅ Micro-DSP | `[🚀 In Integrazione V3]` |
| `drum-voice-hihat` | Hi-Hat Chiuso & Aperto | Percussioni (Singola) | ✅ Vol + Choke | ✅ Micro-DSP | `[🚀 In Integrazione V3]` |
| `drum-voice-tom` | Analog Toms (3 Voci) | Percussioni (Singola) | ✅ Vol + Tune | ✅ Micro-DSP | `[🚀 In Integrazione V3]` |
| `drum-voice-cymbal` | Metallic Cymbal & Crash| Percussioni (Singola) | ✅ Vol + Shimmer| ✅ Micro-DSP | `[🚀 In Integrazione V3]` |
| `drum-voice-woodshaker` | Shaker & Woodblock | Percussioni (Singola) | ✅ Vol + Density| ✅ Micro-DSP | `[🚀 In Integrazione V3]` |
| `ins-theremin-3d` | Theremin 3D Gestuale | Sintetizzatori | ✅ Output Vol | ✅ Supportato | `[✅ Completato V2]` |
| `ins-synth-va` | Virtual Analog PolyBLEP | Sintetizzatori | ✅ Output Vol | ✅ Supportato | `[✅ Completato V2]` |
| `ins-synth-wavetable`| Wavetable Morph Synth | Sintetizzatori | ✅ Output Vol | ✅ Micro-DSP | `[Pianificato V3]` |
| `ins-karplus-pluck` | Kalimba & Acoustic Pluck | Fisico / Acustico | ✅ Output Vol | ✅ Supportato | `[✅ Completato V2]` |
| `ins-felt-piano` | Warm Felt Piano | Fisico / Acustico | ✅ Output Vol | ✅ Supportato | `[✅ Completato V2]` |
| `ins-carillon-box` | Carillon a Manovella | Fisico / Acustico | ✅ Output Vol | ✅ Supportato | `[✅ Completato V2]` |
| `track-node` | **Modulo Canzone / Traccia** | **Core Track** | ✅ Vol + Mute/Solo | ✅ Sub-Chain | `[🚀 In Integrazione V3]` |
| `fx-filtro-svf` | Filtro Naif ZDF SVF | Effetto | ✅ Dry/Wet + Vol| ✅ Micro-DSP | `[✅ Completato V2]` |
| `fx-moog-ladder` | Moog Ladder 24dB | Effetto | ✅ Dry/Wet + Vol| ✅ Micro-DSP | `[✅ Completato V2]` |
| `fx-eco-nastro` | Eco a Nastro Ping-Pong | Effetto | ✅ Dry/Wet + Vol| ✅ Micro-DSP | `[✅ Completato V2]` |
| `fx-riverbero-fdn` | Riverbero Lush FDN | Effetto | ✅ Dry/Wet + Vol| ✅ Micro-DSP | `[✅ Completato V2]` |
| `fx-saturazione-soft`| Saturazione Nastro/Valvola| Effetto | ✅ Dry/Wet + Vol| ✅ Micro-DSP | `[✅ Completato V2]` |
| `fx-chorus-bbd` | Chorus Analogico BBD | Effetto | ✅ Dry/Wet + Vol| ✅ Micro-DSP | `[✅ Completato V2]` |
| `fx-transient-shaper`| Transient Punch Expander| Effetto | ✅ Dry/Wet + Vol| ✅ Micro-DSP | `[🚀 In Integrazione V3]` |
| `util-tape-looper` | **Tape Looper Reel-to-Reel**| **Utility / Sound** | ✅ Loop Vol + SOS| ✅ Animato | `[🚀 In Integrazione V3]` |
| `util-step-sequencer`| **Step Sequencer 8/16** | **Utility / Control** | N/A (Gate/CV) | ✅ Macro Steps | `[🚀 In Integrazione V3]` |
| `util-arpeggiator` | **Arpeggiatore Espressivo**| **Utility / Control** | N/A (Gate/CV) | ✅ Mode Steps | `[🚀 In Integrazione V3]` |
| `util-chord-generator`| **Chord Machine / Accordi**| **Utility / Control** | N/A (Poly CV) | ✅ Voicings | `[🚀 In Integrazione V3]` |
| `util-master-clock` | **Master Clock & Tap Tempo**| **Utility / Sync** | N/A (Clock Pulses)| ✅ Bpm Sync | `[🚀 In Integrazione V3]` |
| `util-lfo-multi` | **LFO Multi-Onda + Trig EOC**| **Utility / Mod** | N/A (CV + Pulse)| ✅ Waveform | `[🚀 In Integrazione V3]` |
| `ut-scale-lock` | Smart Scale Lock | Utility / Pitch | N/A (Quantized CV)| ✅ Scales | `[✅ Completato V2]` |
| `mod-env-follower` | Envelope Follower & Pitch | Modulatore | N/A (Dynamic CV)| ✅ Extractor | `[✅ Completato V2]` |
| `sub-components (21)`| Micro-Componenti Elementari| Sub-Canvas DSP | N/A (DSP Block) | N/A (Palette)| `[🚀 In Integrazione V3]` |
