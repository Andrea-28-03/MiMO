# 13_TIMELINE_AND_GHOST_HANDS_SPEC: Tab `TIMELINE`, `● REC` Unificato & *Ghost Hands* in `STUDIO`

> **Stato del Documento:** Specifica Architetturale & UX Dettagliata (Evoluzione V4.9 → Flusso Completo *Jam-to-Song*)  
> **Riferimenti Normativi:** [12_MIMO_V4_MASTER_VISION.md](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/Architecture/12_MIMO_V4_MASTER_VISION.md) · [11_CODEBASE_STRUCTURE_STANDARDS.md](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/Architecture/11_CODEBASE_STRUCTURE_STANDARDS.md) · [UX_SYSTEM.md](file:///C:/Users/Utente/.gemini/config/plugins/design-ux-studio/skills/ux-architect/references/UX_SYSTEM.md) · [COMPONENT_ANATOMY.md](file:///C:/Users/Utente/.gemini/config/plugins/design-ux-studio/skills/ux-architect/references/COMPONENT_ANATOMY.md)

---

## 1. Principi Guida & UX First (Profilo B: MiMO × FL Studio / Ableton Live)

L'obiettivo è unire la spontaneità fisica di MiMO (mani 3D, piezo, voce, sintetizzatori su canvas) alla precisione di editing di una DAW professionale (FL Studio / Ableton Live / Logic Pro), **senza trasformare `STUDIO` in una DAW complessa** né aggiungere attrito cognitivo al principiante.

### 1.1 Separazione dei Contesti Mentali
| Contesto | Ruolo Esclusivo | Cosa vede l'utente |
| :--- | :--- | :--- |
| **`STUDIO`** | Patching & Performance | Il canvas a nodi, i cavi, i moduli hardware, più un solo tasto **`● REC`** e un toggle opzionale **`👻 Ghost / Micro-Timeline`** (spento di default). |
| **`TIMELINE`** | Arrangiamento, Editing & Mixing | La nuova tab dedicata a schermo intero con tracce allineate al tempo: **Audio Row** (waveform editabili), **MIDI Clip** (espandibili in Piano Roll), **Sotto-corsie Gesti 3D & Effetti** e **Sezioni** (*Intro → Strofa → Ritornello → Outro*). |
| **`LIVE`** | Palco & Scene | Polaroid, Slot Scena S1–S5 e Performance immediata. |
| **`COMMUNITY`** | Scambio & Libreria | Moduli, banchi sonori e pacchetti `.mimopack`. |

### 1.2 Progressive Disclosure (Principiante vs Musicista Pro)
- **Vista Base (Default in `TIMELINE`):** ogni traccia mostra **un blocco pulito** per ciascuna parte suonata (con colore e icona del modulo collegato sul canvas, mini-anteprima note o waveform). Il principiante può spostare, duplicare, accorciare o tagliare i blocchi esattamente come in un video editor intuitivo.
- **Vista Pro (1 click o doppio click / zoom):**
  - Doppio click su una **Clip MIDI** → apre l'editor **Piano Roll polifonico** completo sulla zona inferiore o espansa nella traccia stessa.
  - Zoom verticale o click su **`[▾] Automazioni`** → apre le **sotto-corsie dei gesti 3D, piezo e manopole effetti** con nodi Bézier e disegno a mano libera.
  - Click su una **Clip Audio** → mostra maniglie di **Trim**, **Fade-In/Out**, **Clip Gain** e **Lametta**.

### 1.3 Vincoli Visivi, Accessibilità & Audio Real-Time
- **Estetica Coerente:** sfondo carta/notte, 6 colori funzionali MiMO invariati (`Input 🔵`, `Strumenti 🔴`, `Effetti 🟣`, `Tempo 🟡`, `Mix 🟢`, `Visual 🩷`), contrasto testo `>= 4.5:1`, target interattivi `>= 24×24 px` su desktop (`>= 44×44 px` per i controlli live).
- **Audio Real-Time (Binario 1):** zero allocazioni (`new`, `std::vector::push_back`) e zero mutex bloccanti dentro `AudioEngine::audioDeviceIOCallbackWithContext`. La registrazione audio su disco avviene esclusivamente tramite `juce::AudioFormatWriter::ThreadedWriter` + FIFO lock-free; MIDI e curve di automazione usano ring buffer atomici / snapshot scambiati fuori dal thread audio.
- **Anti-Monolite:** tutti i file sorgenti devono restare rigorosamente sotto le **1.000 righe**.

```mermaid
flowchart LR
    STUDIO["🎨 STUDIO (Jam & Patch)<br/>Premi un solo ● REC"] -->|"Cattura simultanea lock-free:<br/>Audio + MIDI + Gesti 3D + Manopole"| ENGINE["⚙️ Motore Unificato<br/>TimelineProject (.mimosong)"]
    ENGINE -->|"Apri quando vuoi rifinire"| TIMELINE["🎞️ TAB TIMELINE (Base + Pro)<br/>Audio Row • Piano Roll • Curve Gesti • Sezioni"]
    TIMELINE -->|"Riproduce automazioni & note"| GHOST["👻 Ghost Hands in STUDIO<br/>Manopole & cursori 3D animati<br/>(Touch-to-Override immediato)"]
    GHOST -.->|"Modifica dal vivo con ● REC"| ENGINE
```

---

## 2. Step 1 — Pulizia & Fondamenta (Rimozione `30s` Retrospettivo & Vecchio `MAP`)

Prima di costruire il nuovo motore di registrazione unificata, eliminiamo le sorgenti di attrito e interferenza sul microfono:

1. **Rimozione completa Cattura Retrospettiva `30s`:**
   - Rimozione di `btnRetro` (`30s`) da `TransportBarComponent.cpp`.
   - Rimozione dei buffer circolari sempre attivi `retroAudioL`, `retroAudioR`, `retroAudioWriteIdx`, `retroMidiRing`, `retroMidiWriteIdx` e dei relativi metodi (`pushRetroMidiEvent`, `extractRecentRetroMidi`, `extractRecentRetroAudio`, `captureMicRingSnippet`) in `AudioEngine.h`, `AudioEngine.cpp`, `AudioEngineCallback.cpp` e `AudioEngineTriggers.cpp`.
   - **Effetto diretto:** l'ingresso microfono (`inputChannelData[0..1]`) non viene più copiato continuamente in background né conteso con buffer circolari sempre attivi; la registrazione audio attiva avviene solo quando `● REC` è acceso (o quando il utente avvia esplicitamente una take).
2. **Rimozione Vecchio Cassetto `MAP` & `AUTO` separato:**
   - Sostituzione di `SongMapDrawer` e dei pulsanti `btnMap` / `btnAuto` dalla barra trasporto, lasciando la barra trasporto pulita con un **unico `● REC`** (e in Step 4 un discreto toggle `👻 Ghost`).
   - Migrazione delle funzionalità utili di `SongMapModel` (sezioni colorate e progressione accordi) e `AutomationEngine` (interpolazione Catmull-Rom / Bézier) dentro la nuova architettura **`TimelineProject`**.

---

## 3. Step 2 — Motore `● REC` Unificato & Modello Dati (`TimelineProject`)

### 3.1 Comportamento del Tasto Unico `● REC`
Quando l'utente preme **`● REC`** (o tasto `R`) nella barra trasporto:
1. **Count-in opzionale** (`0B / 1B / 2B` già presente in `GlobalTransport`): suona il click di preparazione e allo scattare del Beat 1 avvia la registrazione sincronizzata.
2. **Cattura simultanea per ciascun modulo attivo sul Canvas:**
   - **Strumenti & Sequencer MIDI / Tastiera USB / QWERTY / Piezo → MIDI:** crea (o accoda in Overdub) una **`TimelineClip` di tipo `Midi`** sulla traccia corrispondente allo strumento target, registrando `startBeat`, `durationBeats`, `midiNote`, `velocity` e `microOffset`.
   - **Microfono, Vocal Track, Chitarra / Line-In, Uscite Strumenti audio:** registra un file **WAV 24-bit / 48 kHz** nella cartella progetto `Audio/Takes/` tramite `ThreadedWriter` lock-free e genera una **`TimelineClip` di tipo `Audio`** sulla traccia corrispondente con preview waveform già pronta.
   - **Interazioni Gestuali & Parametri (Webcam 3D, Piezo CV, Manopole, Fader Mixer, Effetti):** ogni parametro che si muove durante `● REC` (o tramite cavo CV attivo verso una manopola) scrive punti nella **`AutomationSubLane`** associata alla traccia del modulo proprietario (es. una manopola del filtro collegata a valle di `VA Synth` compare nella sotto-corsia della catena/strumento oppure su una propria traccia Effetto/Bus se indipendente).
3. **Al termine della registrazione (Stop / Spazio):**
   - Le clip vengono finalizzate e quantizzate ai bordi (opzione *Auto-Round to Bar* per tenere i loop puliti a battuta).
   - Compare un feedback discreto in barra di stato: *"Registrato nella Timeline — [Apri TIMELINE]"*, senza rubare il focus a `STUDIO`.

### 3.2 Schema Dati (`Source/Data/TimelineModel.h / .cpp`)
```text
TimelineProject
├── double loopStartBeat, loopEndBeat; bool loopEnabled;
├── int snapGridMode;              // Off, Bar, Beat (1/4), 1/8, 1/16, 1/32, Triplet
├── int recMode;                   // 0 = Overdub, 1 = Replace (nuova take / comping)
├── vector<TimelineSection> sections
│     ├── id, name ("Intro", "Strofa", "Ritornello", ...)
│     ├── startBeat, lengthBeats, colour
│     └── vector<SectionChord> chords (barOffset, root, type)
└── vector<TimelineTrack> tracks
      ├── id, boundNodeId          // Collega 1:1 al nodo sul Canvas STUDIO
      ├── boundGroupId               // Opzionale: sincronizzato con i Gruppi Ctrl+G di STUDIO (Track Folder)
      ├── name, iconId, colour     // Ereditati dal modulo sul Canvas
      ├── mute, solo, armed, volume, pan
      ├── bool subLanesExpanded    // Stato UI [▾] per mostrare le sotto-corsie
      ├── bool takesExpanded       // Stato UI per espandere le Take impilate (Multi-Take Comping)
      ├── vector<TimelineClip> clips
      │     ├── id, name, colour, muted, takeGroupId, activeTake
      │     ├── kind: Audio | Midi
      │     ├── startBeat, lengthBeats, loopLengthBeats (per Loop Extend)
      │     ├── // Se Audio:
      │     │   filePath, sourceOffsetSec, gainDb, fadeInBeats, fadeOutBeats, pitchSemitones, followBpm
      │     └── // Se Midi:
      │         vector<TimelineMidiNote> notes (pitch, startBeatInClip, lengthBeats, velocity)
      └── vector<AutomationSubLane> subLanes
            ├── id, targetNodeId, paramKey, humanLabel ("Mano DX (Altezza) -> Cutoff"), colour
            ├── bool bypassed, bool visible, float rangeMin, float rangeMax
            └── vector<AutomationPoint> points (beatPos, valueNorm, curveTension)
```
- **Persistenza (`.mimosong`):** `SongProjectManager` salva/carica `TimelineProject` dentro il file `.mimosong` e, con *Collect All & Save*, copia tutti i file WAV delle take nella cartella `Audio/` del progetto.

---

## 4. Step 3 — Tab `TIMELINE` (Architettura UX Raffinata: Potenza DAW × Semplicità MiMO)

### 4.1 Filosofia: Perché NON copiare meccanicamente FL Studio o Ableton
Le DAW tradizionali nascondono azioni semplici dietro **cambio continuo di strumenti** (freccia, lametta, matita, gomma), decine di pulsanti sempre visibili e decine di corsie separate. Su MiMO adottiamo il meglio del mondo Pro eliminando tutta la frizione inutile:
- **Zero Cambio Strumento (*Smart Tool* Contestuale):** un solo cursore intelligente che cambia ruolo in base a **dove appoggi il mouse** sulla clip (come nel workflow più moderno di Logic/Ableton/Studio One), così non resti mai "incastrato" con la gomma o la lametta attiva per sbaglio.
- **Massimo Spazio Verticale alla Musica:** testata superiore snella (`44px`), mini-mappa per orientarsi nei brani lunghi in 1 click, header compatti (`196px` in Vista Base, `240px` in Vista Pro) e **Overlay Automazioni** attivabile col tasto `A` direttamente sopra le clip senza aprire mille corsie se non serve.
- **Coerenza Totale con `STUDIO`:** i **Gruppi `Ctrl+G`** creati nel canvas possono comparire come **Cartelle/Bus collassabili** nella Timeline; cliccare sull'icona dello strumento ti riporta istantaneamente su quel nodo in `STUDIO`.

### 4.2 Navigazione, Empty State & Layout a 5 Zone
- **Accesso:** nuova tab principale nella Dock Inferiore (`BottomDock`) accanto a `STUDIO`, `LIVE`, `COMMUNITY` (e `DESIGN`). La barra Trasporto Globale in basso resta sempre visibile.
- **Empty State Guidato (`Blankslate`):** se il brano non ha ancora clip registrate, invece di una griglia vuota spaesante, mostra un pannello chiaro centrato con:
  1. Una frase breve (*"Suona in STUDIO e premi ● REC, oppure trascina qui un file .wav / .mid"*).
  2. Due azioni dirette: **`● Inizia a Registrare in STUDIO`** e **`+ Importa Audio / MIDI`**.

```text
+-----------------------------------------------------------------------------------+
| [1] TESTATA SNELLA (44px)                                                         |
| [Base | Pro] | Snap: [Auto v] | [A] Overlay Gesti | [Overdub | Take] | [⤢ Fit]    |
+-------------------+---------------------------------------------------------------+
| [2] MINI-MAPPA OVERVIEW + BARRA SEZIONI (Intro | Strofa | Ritornello) + RULER A-B |
+-------------------+---------------------------------------------------------------+
| [3] TRACK HEADERS | [4] ARRANGEMENT CANVAS (Smart Tool • Drag&Drop • Playhead)    |
| (196px / 240px)   |                                                               |
| ▼ [Gruppo] Beat   |  [─────── Cartella Gruppo Beat (VU aggregato) ──────────]     |
|  [Icona] Drum Kit |   [■■■■■■■ Clip MIDI Drum ■■■■■■■]  [■■■■■■■ Loop x2 ■■■■■■]  |
|   M S   [▾] (2)   |     └─ Overlay / Corsia: Mano DX (Altezza) -> Cutoff ~~/\~~~  |
|  [Icona] Voce Mic |   [〰〰〰〰 Audio Row Voce (Take 1 ★ / Fade / Trim) 〰〰〰〰]    |
+-------------------+---------------------------------------------------------------+
| [5] DETAIL INSPECTOR / PIANO ROLL INTEGRATO (Si apre al doppio click su Clip)     |
| Tastiera (Scale Fold) + Ghost Notes + Velocity + Quantize Elastico + Refine Gesti |
+-----------------------------------------------------------------------------------+
```

#### Zona 1 — Testata Snella (`44px`, Zero Affollamento)
- **Switch `Base | Pro`:**
  - *Vista Base:* header compatti (`196px`), solo controlli essenziali (`Icona`, `Nome`, `M`, `S`, `Volume`), zero parametri tecnici esposti.
  - *Vista Pro:* header completi (`240px`) con `Arm [●]`, `Pan`, espansione `Take` per comping, tensioni Bézier e strum di precisione.
- **Snap Adattivo (`Auto` di default):** la griglia si adatta automaticamente allo zoom (`1 Bar` da lontano, `1/4` o `1/16` quando zoommi vicino), con override rapido (`OFF`, `1 Bar`, `1/4`, `1/8`, `1/16`, `1/32`, `Terzine`, più **Snap ai Transienti** sulle Audio Row). Tenere **`Shift`** durante qualsiasi drag sospende temporaneamente lo snap.
- **Toggle `[A] Overlay Automazioni`:** mostra o nasconde in 1 click le curve dei gesti 3D/manopole **direttamente in sovrimpressione semitrasparente sulle clip**, risparmiando spazio verticale.
- **Selettore `Overdub | Take`:** decide se registrare sopra una clip esistente fonde le note (*Overdub*) oppure crea una nuova Take impilata (*Take Comping*).
- **Icone Rapide:** `+ Sezione`, `Follow Playhead` (si disattiva da solo appena scrolli manualmente, con pillola *"↺ Segui Playhead"* per riagganciarsi), e `⤢ Fit Tutto` (`Z`).

#### Zona 2 — Mini-Mappa Overview, Sezioni & Ruler A–B
- **Mini-Mappa Overview (striscia `14px` in cima):** mostra tutta la canzone dall'inizio alla fine con blocchi colorati miniaturizzati; cliccare o trascinare la finestra visibile sposta istantaneamente la vista su brani lunghi senza perdersi.
- **Barra Sezioni Colorate (*Intro, Strofa, Pre-Rit, Ritornello, Bridge, Outro*):**
  - Trascinabili per riordinare o ridimensionare, con doppio click per rinominare e opzione **progressione accordi** integrata nella sezione.
  - Click su una sezione in Play = salto quantizzato al Beat 1; doppio click = imposta il Loop `A–B` sull'intera sezione.
  - Tasto **`⤢ Duplica Sezione`** (sposta in avanti ciò che segue o duplica insieme clip + automazioni della sezione in 1 gesto!).
- **Ruler Battute (`1  2  3  4 ...`):** click sposta il Playhead; trascinamento nella fascia alta definisce il **Loop A–B**.

#### Zona 3 — Track Headers (Sincronizzati a `STUDIO`)
- **Identità Visiva & Ponte 1-Click:** barra verticale col colore della famiglia MiMO (`🔴 Strumenti`, `🟣 Effetti`, `🔵 Input`) + **Icona del modulo** cliccabile per saltare in `STUDIO` direttamente su quel nodo.
- **Gruppi `Ctrl+G` come Tracce Cartella:** se in `STUDIO` hai raggruppato dei moduli con `Ctrl+G`, nella Timeline appaiono raggruppati sotto una riga Cartella collassabile (`▼`/`▶`) con Mute/Solo/Volume di gruppo sincronizzati!
- **Controlli Puliti:**
  - Titolo editabile (doppio click), **`[M]` Mute**, **`[S]` Solo**, mini-VU live, fader Volume (e `Arm [●]` + `Pan` in Vista Pro).
  - **Pulsante `[▾] Gesti (N)`:** visibile solo quando la traccia ha almeno 1 automazione/gesto registrato (evita bottoni inutili su tracce senza automazioni); espande le sotto-corsie dedicate sotto alla traccia.
- **Drag & Drop Esterno + `+ Traccia`:** puoi trascinare file `.wav`, `.mp3`, `.flac`, `.ogg` o `.mid` direttamente dal PC su una traccia (o sullo spazio vuoto per crearne una nuova collegata a un Sampler/Synth).

#### Zona 4 — Arrangement Canvas & *Smart Tool* Contestuale
Un unico cursore cambia comportamento in modo chiaro e prevedibile (con feedback immediato dell'icona cursore):

| Dove punti il mouse | Azione al Drag / Click | Scorciatoia o Modificatore |
| :--- | :--- | :--- |
| **Corpo centrale della Clip** | Sposta la Clip nel tempo (o tra tracce compatibili) | `Alt + Drag` = Duplica al volo · `Shift + Drag` = No Snap |
| **Bordo inferiore Sinistro / Destro** | **Trim** non-distruttivo (accorcia o scopri inizio/fine) | `Shift + Drag` = Trim continuo senza griglia |
| **Bordo superiore Destro** | **Loop Extend** (ripete il pattern mostrando le tacche) | Funziona sia su Clip MIDI sia su Loop Audio |
| **Angoli superiori Sinistro / Destro** | **Fade-In / Fade-Out** con curva visiva fluida | Click destro sull'angolo = cambia curva (Lineare / Log / S) |
| **Centro superiore della Clip Audio** | **Clip Gain** (`-24 dB .. +12 dB`) con waveform dinamica | Doppio click = reset `0.0 dB` |
| **Linea di separazione / Hover forbice** | **Split (Taglia)** esattamente sul punto o sul Playhead | Tasto rapido **`S`** taglia le clip selezionate al Playhead/cursore |
| **Spazio vuoto della traccia** | **Doppio click** crea nuova Clip MIDI vuota (4 battute) | Trascinamento su spazio vuoto = selezione a rettangolo (*Marquee*) |
| **Sotto-corsia o Overlay (`A`)** | Click su linea = aggiungi nodo · Drag = sposta · Doppio click nodo = elimina | `Alt + Drag` segmento = curva tensione · Drag continuo = disegna a mano libera |

**Funzionalità Audio Row Avanzate (senza appesantire l'UI):**
- **Multi-Take Comping:** se registri più volte sullo stesso tratto in modalità `Take`, le registrazioni si impilano sotto alla clip principale (`Take 1`, `Take 2`, `Take 3 ★`). Cliccando o selezionando una porzione di una Take la promuovi subito sulla traccia attiva (con micro-crossfade automatici tra i tagli!).
- **Follow BPM (*Time-Stretch / Pitch Lock*):** toggle per adattare automaticamente una clip audio importata o registrata quando cambi il BPM globale del progetto.
- **Crossfade Automatico:** sovrapporre due Audio Row sulla stessa traccia crea automaticamente una sfumatura incrociata visibile senza click digitali.

**Sotto-Corsie Gesti 3D & Automazioni (MiMO-Native):**
- **Nomi Umani Leggibili:** niente sigle tecniche tipo `param:cutoff` — la corsia mostra automaticamente `🖐️ Mano DX (Altezza) → Filtro Cutoff` o `🥁 Piezo 1 → Decay`.
- **2 Strumenti Magic-Refine per i Gesti 3D:**
  1. **`✨ Semplifica / Smooth`:** trasforma una registrazione tremolante fatta a mezz'aria con la mano in una curva pulita a 6–12 nodi Bézier modificabili al volo.
  2. **`↕ Scala Range (Min/Max)`:** restringe o sposta l'escursione di una curva già registrata (es. porta un sweep `0%–100%` a `30%–75%`) senza doverla ridisegnare o riregistrare!

#### Zona 5 — Detail Inspector / Piano Roll Integrato (Aperto al Doppio Click)
Si apre nella parte inferiore (ridimensionabile, chiudibile con `Esc` o `[✕]`) solo quando vuoi fare editing chirurgico:
- **Clip MIDI → Piano Roll Polifonico Pro:**
  - Tastiera verticale scrollabile con **evidenziazione Scala di Progetto** + pulsante **`Fold Scala`** (nasconde i tasti fuori scala: utilissimo per principianti e neofiti!) + **`Blocca in Scala`**.
  - **Ghost Notes:** mostra in leggera trasparenza sullo sfondo le note delle altre tracce MIDI sovrapposte nelle stesse battute (stile FL Studio!), così scrivi bassi e melodie perfettamente in armonia con gli accordi.
  - Editing durata note, selezione multipla, corsia **Velocity**, **Quantize Elastico (`0%–100%`)**, **Humanize**, **Legato** e trasposizione `↑ / ↓`.
- **Clip Audio → Editor Audio di Precisione:** waveform ingrandita, Trim fine al campione, Pitch Transpose (`-24 .. +24 st`), `Reverse`, `Normalize` e scelta tipo Fade.
- **Clip/Corsia Gesti → Pannello Refine Automazione:** slider `Smooth`, `Scala Min/Max` e `Quantizza Punti alla Griglia`.

### 4.3 Scorciatoie da Tastiera Essenziali (Zero Modalità Complicate)
- `Spazio`: Play / Stop
- `R`: Avvia / Ferma `● REC` unificato
- `S`: Taglia (Split) la clip selezionata al cursore o al Playhead
- `A`: Attiva / Disattiva Overlay Automazioni sopra le clip
- `Z`: Zoom sulla selezione (oppure `Adatta Tutto` se nulla è selezionato)
- `Ctrl + D`: Duplica clip, sezione o note selezionate
- `Ctrl + Z` / `Ctrl + Shift + Z`: Undo / Redo completo
- `Alt + Drag`: Duplica clip trascinando (oppure curva la tensione su un segmento di automazione)
- `Shift + Drag`: Bypassa temporaneamente la griglia di Snap
- `Ctrl + Rotella` / `Alt + Rotella`: Zoom orizzontale / verticale tracce
- `M` / `Canc`: Mute/Unmute clip selezionata (`M`) · Elimina selezione (`Canc`)

---

## 5. Step 4 — Controllo Granulare & *Ghost Hands* in `STUDIO`

L'obiettivo è dare a chi preferisce restare dentro `STUDIO` un controllo preciso sull'esecuzione della Timeline **senza mai affollare il canvas di default**.

### 5.1 Toggle Discreto & Micro-Barra Timeline in `STUDIO`
- Nella barra trasporto (o in alto a sinistra in `STUDIO`) compare una pillola discreta: **`👻 Ghost`**, **spenta di default**.
- Quando viene attivata:
  1. Compare in alto in `STUDIO` una **Micro-Barra Timeline** sottile (`38px` d'altezza):
     - Mostra i blocchi colorati delle **Sezioni** (*Intro, Strofa, Rit...*) cliccabili per saltare al volo al Beat 1 successivo.
     - Mostra uno **Scrubber di battuta** continuo trascinabile per posizionarsi esattamente dove si vuole.
     - Mostra il mini-indicatore **Loop A–B** e quali tracce hanno automazioni attive.
  2. Sul canvas si accendono le **Ghost Hands** sui nodi coinvolti.

### 5.2 Comportamento Visivo & Interattivo delle *Ghost Hands*
- **Sulle Manopole & Fader:**
  - Oltre all'indicatore reale del parametro, compare un **anello / cursore fantasma pastello semitrasparente** (`alpha ~0.65`, con piccolo alone animato) che mostra il movimento riprodotto dalla Timeline in tempo reale.
- **Sui Moduli Webcam 3D (`hw-eye` e moduli Vision):**
  - Compare un **pallino / cursore fantasma "Mano Registrata"** sopra il preview o sugli assi X/Y/Z che si muove esattamente come si era mossa la tua mano durante la registrazione.
- **Meccanica *Touch-to-Override* (Stile Ableton Live / Logic):**
  - Se la manopola è guidata dalla Timeline, sul nodo compare un piccolo badge **`GHOST`**.
  - Appena **tocchi la manopola** (o muovi la mano 3D davanti alla webcam se l'ingresso live è attivo) e `● REC` è **spento**, la manopola entra in **`OVERRIDE`** (badge ambra): il tuo gesto dal vivo vince immediatamente sulla curva registrata così puoi sperimentare nuove variazioni.
  - Un click sul piccolo tasto di ripristino (**`↺ Ripristina Ghost`** sul nodo o nella Micro-Barra, equivalente alla freccia arancione *Re-enable Automation* di Ableton) restituisce istantaneamente il controllo alla Timeline.
  - Se invece **`● REC` è acceso** mentre tocchi la manopola o muovi la mano 3D, MiMO entra in modalità **Write / Overdub**: sovrascrive in diretta quel tratto di curva nella `Timeline`!

---

## 6. Roadmap di Implementazione Modulare C++ (Zero-Monolite)

Per mantenere ogni file sotto le **1.000 righe** e garantire che `MiMO Hub.exe` compili e suoni perfettamente a ogni step:

| Step | File da Creare / Modificare | Responsabilità & Criterio di Verifica |
| :--- | :--- | :--- |
| **Step 1 — Pulizia `30s` & vecchio `MAP`** | Modifica: `TransportBarComponent.cpp`, `AudioEngine.h/.cpp/.Callback/.Triggers`, `MainComponent.h/.cpp`, `SongProjectManager.cpp`, `CMakeLists.txt`.<br>Rimozione/archiviazione: `SongMapDrawer.*`. | Nessun buffer circolare sempre attivo sul microfono; barra trasporto pulita con un solo `● REC`. Build Release `exit 0` + test registrazione/riproduzione microfono pulita. |
| **Step 2 — Motore `● REC` Unificato & `TimelineModel`** | Nuovi: `Source/Data/TimelineModel.h/.cpp`, `Source/Audio/TimelineRecorder.h/.cpp` (ThreadedWriter WAV + FIFO MIDI/Auto lock-free), `Source/Audio/TimelinePlaybackEngine.h/.cpp`.<br>Modifica: `AudioEngineCallback.cpp`, `SongProjectManager.cpp`. | Premere `● REC` cattura contemporaneamente WAV audio, note MIDI e movimenti di manopole/3D sincronizzati a `GlobalTransport`, e li riproduce in Play. Build Release `exit 0`. |
| **Step 3 — Tab `TIMELINE` (Base + Pro)** | Nuovi: `Source/GUI/TimelineView.h/.cpp` (layout 5 zone + Empty State), `Source/GUI/TimelineTrackRenderer.cpp` (Audio Row + Take Comping + MIDI + Curve Bézier/Overlay `A`), `Source/GUI/TimelineInteraction.cpp` (Smart Tool contestuale, Split `S`, Snap Auto, Drag&Drop file), `Source/GUI/TimelineDetailEditor.cpp` (Piano Roll + Ghost Notes + Scale Fold + Refine Gesti).<br>Modifica: `CanvasModels.h` (`ActiveTab::Timeline`), `BottomDock.cpp`, `MainComponent.cpp`. | Tab `TIMELINE` fluida a 60 FPS senza cambi di tool manuali, sincronizzata coi Gruppi `Ctrl+G`, Audio Row & Take Comping, Piano Roll al doppio click e scorciatoie `S/A/Z/Alt+Drag`. Build Release `exit 0`. |
| **Step 4 — Micro-Timeline & *Ghost Hands* in `STUDIO`** | Nuovi: `Source/GUI/StudioGhostOverlay.h/.cpp` (Micro-Barra Timeline + rendering Ghost Hands su manopole/Vision + `Touch-to-Override`).<br>Modifica: `CanvasRenderer.cpp`, `CanvasNodeRenderer.cpp`, `CanvasInteraction_DragDrop.cpp`, `MainComponent.h/.cpp`. | Toggle `👻 Ghost` spento di default; se acceso mostra Micro-Barra + movimento registrato sui moduli con `Touch-to-Override`, `Re-enable` e `Write` durante `● REC`. Build Release `exit 0`. |
