# 14_TIMELINE_MIXER_DAW_GUIDELINES: Regole Normative `SongMixer` × `TIMELINE`, Cattura Multi-Formato, Toolbar DAW & Layout a 3 Dock

> **Stato del Documento:** Linea Guida Architetturale & UX Ufficiale (Approvata con il Designer)  
> **Profilo UX:** **Profilo B — Strumenti Creativi, Interattivi & Audio** ([UX_SYSTEM.md](file:///C:/Users/Utente/.gemini/config/plugins/design-ux-studio/skills/ux-architect/references/UX_SYSTEM.md))  
> **Riferimenti:** [13_TIMELINE_AND_GHOST_HANDS_SPEC.md](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/Architecture/13_TIMELINE_AND_GHOST_HANDS_SPEC.md) · [12_NODI_PIN_E_CONNESSIONI.md](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/Architecture/12_NODI_PIN_E_CONNESSIONI.md) · [THIRD_PARTY_CREDITS.md](file:///H:/Il%20mio%20Drive/5.%20Programmazione%20MIMO/MiMO_Project/THIRD_PARTY_CREDITS.md)

---

## Principio Fondante

In **MiMO Hub**, **`STUDIO`** è il banco di lavoro dove si costruiscono strumenti, collegamenti, sensori ed effetti; **`TIMELINE`** è la vista di arrangiamento e registrazione di **tutto e solo ciò che arriva al `SongMixer`** (l'uscita audio del brano).

Se un modulo in `STUDIO` non è collegato a un `SongMixer`, resta sul banco di lavoro senza sporcare la `TIMELINE` né essere registrato.

---

## Regola 1 — Il `SongMixer` come Unico Cancello della `TIMELINE`

### 1.1 Regola di Visibilità & Inclusione
1. **Solo ciò che è collegato a un `SongMixer`** entra nella `TIMELINE` e partecipa a `● REC`:
   - Ogni canale del `SongMixer` (`audio:mimo` / connessioni auto da `rockpi`, oppure ingressi espliciti `audio:ch1..N`) genera/sincronizza **1 Traccia** dedicata nella `TIMELINE` (etichettata con il canale Mixer, es. `CH 1 · VA Synth`).
   - Il **`SongMixer` non compare mai come riga/traccia nella lista della `TIMELINE`**: funge esclusivamente da cancello/filtro per i suoi canali `CH 1..N` e vive nel **Mixer Orizzontale** (`M`) e nell'**Inspector** (`I`).
2. **Moduli Scollegati:** qualsiasi nodo creato in `STUDIO` che non raggiunge nessun ingresso di un `SongMixer` **non appare** nella `TIMELINE` e non registra nulla.
3. **Protezione Dati Salvati (Zero Perdita Silenziosa):** se una traccia nella `TIMELINE` contiene già clip o curve registrate dall'utente e l'utente scollega temporaneamente il cavo dal `SongMixer` in `STUDIO`, la traccia **non viene cancellata**: resta visibile con un badge ambra **`⚠ Scollegata dal Mixer`** e due azioni rapide (*"Ricollega al Mixer"* / *"Elimina traccia"*).

### 1.2 Algoritmo di Attraversamento del Grafo (`Studio → Timeline`)
Per ogni `SongMixer` presente in `nodes`:
1. **Backward Walk dagli Ingressi Canale:** per ciascun ingresso attivo del Mixer (`mixerChannels[i]`: `boundSourceNodeId` per auto-MiMO oppure `cables` con `targetPinId == "audio:chK"`):
   - Risali a ritroso lungo i cavi audio (`isAudioCableRoute`) attraverso eventuali `NestedEffect` in cascata.
   - Tutti i `NestedEffect` incontrati lungo la catena diventano la **Catena FX ordinata** della traccia (memorizzati come metadati `fxNodeIds` sulla `TimelineTrack`, **mai** come tracce separate).
   - Il nodo generatore alla radice della catena (`InstrumentNode`, `HardwareModule` audio/mic, `VocalAudioTrack`, `Sampler`, `Buddy`) diventa il **`nodeId` proprietario** della traccia (`CH K`), ereditandone nome, colore famiglia e stato gruppo `Ctrl+G`.
2. **Ingressi Controller & Sensori sulla Catena:** risali anche i cavi MIDI/Trigger/CV/Modulation diretti verso il generatore o verso i suoi `NestedEffect`:
   - Questi non generano tracce proprie, ma identificano le **Sorgenti di Input & Controllo** della traccia (es. `🎹 Tastiera MIDI`, `🖐️ Mani 3D`, `🥁 Piezo`, `🎛️ Sequencer`).
3. **Forward Walk dall'Uscita Mixer:** eventuali `NestedEffect` collegati in uscita dal `SongMixer` appaiono come **Catena FX Master** dentro la traccia `SongMixer (Master)`.

---

## Regola 2 — Tassonomia Normativa di Tutti i Componenti (`NodeType`)

| Componente in `STUDIO` | Ruolo in `TIMELINE` | Cosa registra durante `● REC` | Dove si modifica in `TIMELINE` |
| :--- | :--- | :--- | :--- |
| **`InstrumentNode` MIDI / Synth / Drum / Sampler** *(collegato al Mixer)* | **1 Traccia Strumento** legata a `CH K` | **Clip MIDI** nel formato nativo (note, velocity, durata) + *opzionale* stampa **Audio ROW** del canale Mixer | **Piano Roll** (doppio click) + controlli `Gain / Pan / EQ / FX` |
| **`VocalAudioTrack` / `VocalSketchBuddy` / Mic / Line-In** *(collegato al Mixer)* | **1 Traccia Audio** legata a `CH K` | **Audio RAW** (WAV 24-bit / 48 kHz) catturato direttamente dal flusso audio del canale Mixer | **Ispettore Audio** (waveform, Trim, Slip, 5 Curve Fade, Pitch, Multi-Take) |
| **`NestedEffect`** *(Reverb, Delay, Filtro, EQ, VST3 FX)* | **MAI traccia separata.** Pillola FX nell'**Inspector** e nell'**Header** della traccia proprietaria | Ogni manopola/parametro mosso (a mano o via CV/Mano 3D) scrive una **Sotto-Corsia Automazione** sotto la traccia proprietaria | Click sulla pillola FX = apri/bypassa; sotto-corsia `[▾]` = modifica punti e curve |
| **`HardwareModule`: Mani 3D (`hw-eye`), Piezo, Tastiera MIDI, Utility Sequencer/LFO** | **MAI traccia audio separata.** Badge sorgente sulla traccia che pilotano | - Note MIDI → nella clip della traccia pilotata<br>- **Mani 3D (`X / Y / Z`) & CV** → **Curve Gesti 3D** modificabili sulle tracce/parametri modulati (o traccia *Theremin / Strumento 3D* se suonano audio diretto) | Editor Curve Gesti 3D con **Link Pill Umano** + Modificatori non distruttivi |
| **`SongMixer` (Canali + Uscita Master)** | **MAI riga nella lista tracce.** Sync 1:1 di tutti i canali `CH 1..N` nel **Mixer Orizzontale** e nell'**Inspector** | Automazioni di Volume/Pan/EQ/Mute dei singoli canali nel Mixer Drawer | **Mixer Drawer (Basso `M`)** e **Channel Strip (Sinistra `I`)** |
| **Gruppi `Ctrl+G` di `STUDIO`** | **Tracce Cartella collassabili (`▼`/`▶`)** sopra i canali membri | Mute/Solo/Volume aggregati di gruppo | Header Cartella nella `TIMELINE` |
| **Moduli non collegati al `SongMixer`** | **Nascosti** nella `TIMELINE` (salvo tracce con clip già registrate → badge avviso) | **Nulla** | In `STUDIO` finché non vengono collegati al `SongMixer` |

---

## Regola 3 — Registrazione Unificata nel Formato Originale più Editabile

Quando l'utente preme **`● REC`** (con o senza **`R`** armato manualmente):

1. **Auto-Arm Intelligente sulle Tracce del `SongMixer`:**
   - Se una o più tracce hanno `R` (`recordArmed`) attivo, registra su quelle tracce.
   - Se **nessuna** traccia ha `R` attivo, arma automaticamente le tracce **collegate al `SongMixer`** in base agli ingressi attivi (se c'è una traccia selezionata parte da quella, altrimenti registra su tutti i canali attivi del `SongMixer` che ricevono note MIDI, audio dal microfono/strumento o gesti 3D).
2. **Cattura nel Formato Originale (Mai Perdita di Modificabilità):**
   - **Strumenti MIDI / Drum / Sampler / Sequencer:** cattura eventi MIDI (NoteOn/NoteOff, Velocity) nella clip MIDI live, mantenendo ogni singola nota editabile nel Piano Roll.
   - **Canali Audio / Microfoni / Voce / Buddy / Uscita Mixer:** cattura il segnale audio reale del canale `SongMixer` (o del bus audio del canale prima/dopo gli effetti in base al *REC Point*) in WAV 24-bit/48 kHz lock-free tramite `ThreadedWriter`, creando una **Audio ROW** con waveform animata in diretta.
   - **Mani 3D (`latestEyeState.palmX / palmY / palmZ / hasHand`) & Manopole:**
     - Ogni cavo CV / modulazione da `hw-eye` (o controller 3D) verso uno strumento/effetto collegato al `SongMixer` registra **in diretta** la curva del gesto sulla sotto-corsia della traccia di destinazione durante `● REC`.
     - Se lo strumento è controllato direttamente dalle mani 3D (es. Theremin o moduli 3D diretti), registra le corsie dedicate `🖐️ Mano X`, `🖐️ Mano Y`, `🖐️ Mano Z` modificabili con gli stessi strumenti delle curve.
3. **Feedback Immediato Visibile (`< 100ms`):**
   - Durante il **Count-In**: banner chiaro in alto sulla griglia (`COUNT-IN: 4..1`), senza cancellare la posizione del Playhead.
   - Appena parte `● REC`: compare **subito** la clip/curva rossa `● REC` che cresce in tempo reale seguendo il Playhead (Audio waveform live, note MIDI disegnate al volo, punti curva 3D disegnati al volo).
   - Se allo stop non è arrivato nessun segnale MIDI né audio né gesto su una traccia auto-armata, la clip vuota viene ripulita; su tracce armate manualmente con input silente viene mostrato un toast chiaro (*"Nessun segnale ricevuto sul canale — controlla ingresso in STUDIO"*).

---

## Regola 4 — Sistema Intuitivo & Creativo per Curve Gesti 3D (Mani) e Automazioni

Prendendo spunto in clean-room da **OpenDAW** (*Value Regions*), **ML Studio** (*LFO/Scale/Brush*) e **Ardour** (*Thinning/Touch*), le curve delle mani 3D devono essere **immediate da capire** e **facili da trasformare**:

### 4.1 Link Pill Umano + Ricollega in 1 Click
- Ogni sotto-corsia mostra una **Link Pill** chiara con colori famiglia:
  `🖐️ Mano DX (Y) ──▶ Cutoff (Filtro)`
- **Click sulla destinazione (`Cutoff`)**: apre un menu rapido per **ricollegare** (spostare o duplicare) quella curva già registrata verso un altro parametro dello strumento o della sua catena FX (es. da *Cutoff* a *Reverb Mix*), senza dover riregistrare il gesto!
- **Toggle Bypass `[●/○]`** e stato visivo **Ghost Hands** in `STUDIO` (`Touch-to-Override`).

### 4.2 Modificatori Non-Distruttivi ("Effetti sulla Curva")
Nella testata della sotto-corsia Gesti 3D (e nel Detail Editor basso quando selezioni una curva) sono disponibili azioni rapide e reversibili:
1. **`✨ Fluidifica (Smooth)`:** riduce il tremolio della mano con algoritmo *Triangle-Area Thinning* + media mobile, trasformando centinaia di micro-campioni in nodi Bézier puliti.
2. **`📐 Fade In / Fade Out Curva`:** applica una rampa morbida all'inizio o alla fine della registrazione verso il valore di riposo del parametro (evita salti bruschi quando la mano entra o esce dall'inquadratura!).
3. **`↕ Scala Range (Min / Max)`:** comprime o sposta l'escursione (es. porta un gesto `0%–100%` dentro `30%–75%` per evitare saturazioni).
4. **`🪜 Step / Quantizza Ritmo`:** campiona la curva fluida della mano in gradini ritmici (`1/4`, `1/8`, `1/16`) sincronizzati al BPM.
5. **`⇅ Inverti` & `〰️ Sovrapponi LFO`:** ribalta il movimento della mano (`1 - val`) o somma una leggera oscillazione ritmica.
6. **Pennello & Rampe:** `Alt + Drag` disegna a mano libera; `Ctrl + Drag` su segmento modifica la tensione della curva; `S` divide la curva o la rende riutilizzabile.

### 4.3 Clip Gesti 3D Riutilizzabili
- Ogni registrazione di gesto 3D può essere salvata/trascinata nel **Picker di Destra (`Gesti 3D`)** come **Clip Gesto** riutilizzabile (es. *"Sweep Mano Crescendo 4 Bar"*) da incollare su qualsiasi altra traccia o parametro!

---

## Regola 5 — Layout DAW Completo a 3 Dock Richiudibili + Centro Fisso

Ispirazione clean-room da **ML Studio**, **OpenDAW** e **Ardour**, adattata al **Profilo B MiMO** (pulito in *Vista Base*, potenza DAW completa in *Vista Pro*):

```text
+----------------------------------------------------------------------------------------------------------+
| [TOP BAR 40px — 5 CLUSTER]                                                                               |
| [1.DOCKS: I P E M] | [2.TOOLS: 1 Smart 2 Paint 3 Cut 4 Mute (+Pro: 5 Range 6 Slip 7 Scrub)]              |
| [3.SNAP&EDIT: 🧲|Auto▾ ⚡Edit▾ (+Pro: Overdub|Take Punch Xfade Ripple)] | [4.CREA&LAYER: +Crea▾ A ≡▾]  |
| [5.NAVIGAZIONE: ↶ ↷ | Follow | - Fit + ↕ Z | Base|Pro | ▶]                                               |
| [HINT BAR DISCRETA: stato tool attivo + modificatori rapidi (Shift=No Snap · Alt=Duplica · Dx=Menu)]     |
+------------------+-----------------------------------------------------------------------+---------------+
| [DOCK SINISTRA]  | [CENTRO FISSO]                                                        | [DOCK DESTRA] |
| INSPECTOR (I)    | +-------------------------------------------------------------------+ | PICKER / POOL |
| (~250px, splitt) | | MINIMAP OVERVIEW (26px)                                           | | (P, chiuso    |
|                  | +-------------------------------------------------------------------+ |  default)     |
| • Traccia/Canale | | SEZIONI (Intro | Strofa | Rit...) + RULER BATTUTE & LOOP          | |               |
| • REC Source:    | +-------------------+-----------------------------------------------+ | [Pattern MIDI]|
|   [Mic/MIDI/3D]  | | TRACK HEADERS     | ARRANGEMENT CANVAS                            | | [Audio / Take]|
| • Catena FX      | | CH1 VA Synth      |  [Clip MIDI]  [Clip MIDI LINK]                | | [Gesti 3D]    |
|   [EQ] [Reverb]  | |  R M S [▾]        |   └─ 🖐️ Mano Y -> Cutoff ~~/\~~~              | | [Sample/Loop] |
|   (+ Automaz.)   | | CH2 Voce Mic      |  [〰〰 Audio ROW (Fade / Trim) 〰〰]            | |               |
| • Channel Strip  | |  R M S [▾]        |                                               | | (Drag&Drop    |
|   Fader/Pan/VU   | | [MST] SongMixer   |  [Master / Bus / Automazioni]                 | |  su griglia)  |
| • Clip Selez.:   | +-------------------+-----------------------------------------------+ |               |
|   Gain/Fade/Pitch+-----------------------------------------------------------------------+---------------+
|                  | [DOCK BASSO - CASSETTO CONTESTUALE (E / M, chiuso di default, splitter)]               |
|                  | • Micro-Toolbar dedicata (Piano Roll / Audio / Gesti)                                 |
|                  | • Tab 1: [Detail Editor] | Tab 2: [Mixer Orizzontale CH 1..N + Master]                |
+------------------+-----------------------------------------------------------------------+---------------+
```

### 5.1 Stati Obbligatori UX (`ux-architect`)
- **Empty State:** pannello guidato con CTA chiara (distinguendo *"Nessun modulo collegato al SongMixer in STUDIO"* → bottone *"Vai a STUDIO per collegare un modulo"*, da *"Tracce pronte, nessuna clip"* → *"Premi ● REC o importa Audio/MIDI"*).
- **Live REC & Count-In:** indicazione chiara e non bloccante (`COUNT-IN: N`, clip/curva rossa `● REC` in crescita live).
- **Scollegata dal Mixer:** badge ambra sulla traccia che ha clip salvate ma non è più collegata a un `SongMixer`.
- **Docking & Splitter:** tutti e 3 i dock (`Sinistra I`, `Destra P`, `Basso E/M`) hanno splitter trascinabili con limiti min/max sicuri e persistenza dello stato UI; in *Vista Base* partono chiusi/essenziali per massimo respiro visivo.
- **Tastiera & Accessibilità (Zero Conflitti):** `I` (Inspector), `P` (Picker/Pool), `E` (Detail Editor), `M` / `F9` (Mixer Drawer), `1–7` oppure `V` / `B` / `C` / `T` / `W` / `U` / `Y` per i 7 tool, `G` (Snap ON/OFF), `A` (Automazioni), `F` (Zoom Fit), `Z` (Zoom Selezione), `R` (REC globale), `Spazio` (Play/Stop), `Esc` (chiude drawer/popup attivo e torna a *Smart Tool*).

### 5.2 Top Toolbar DAW a 5 Cluster, Palette Tool Completa (7 Strumenti) & Detail Micro-Toolbar

Per evitare una fila piatta di pillole testuali non raggruppate, la Top Bar adotta **5 Cluster visivi con vaschette e separatori** coerenti con `TransportBarComponent.cpp`, **icone vettoriali JUCE nitide**, target minimi `>= 28×28 px`, contrasto Light/Dark `>= 4.5:1`, freccia **Overflow `▶`** automatica su finestre strette (stile ML Studio: nessuna sovrapposizione tra `960px` e `1920px`) e una **Hint Bar discreta** da 1 riga che mostra il comportamento del tool attivo e i modificatori rapidi (`Shift = No Snap · Alt = Duplica · Dx = Menu`).

#### Palette Tool del Tool Rack (4 sempre visibili in Base + 3 chirurgici in Pro)
| Tool | Scorciatoie | Ruolo & Ispirazione DAW | Comportamento in `TIMELINE` |
| :--- | :---: | :--- | :--- |
| **1. Smart / Select** | `1` / `V` | Cursore contestuale (*Logic / Ableton / Studio One*) | Sposta clip, trim ai bordi, fade sugli angoli superiori, clip gain al centro, marquee su area vuota. |
| **2. Paint / Draw** | `2` / `B` | Disegno & pennello ripetizioni (*FL / ML Studio*) | Click/drag su vuoto crea clip MIDI o replica la clip/pattern attivo a passo di griglia (`Click Dx` su clip elimina). |
| **3. Slice / Cut** | `3` / `C` | Lametta con guida live (*ML Studio / Ardour*) | Mostra linea guida verticale in anteprima sulla griglia e taglia al click (`Shift+Drag` taglia su più tracce). |
| **4. Mute Clip** | `4` / `T` | Silenziamento rapido (*FL / ML Studio*) | Click o trascinamento continuo sulle clip per silenziarle/riattivarle al volo durante l'arrangiamento. |
| **5. Range / Time Select** *(Pro)* | `5` / `W` | Selezione fascia temporale (*OpenDAW / Ardour*) | Seleziona un intervallo di tempo su 1 o più tracce per *Taglia / Copia / Duplica / Elimina / Imposta Loop A–B*. |
| **6. Slip** *(Pro)* | `6` / `U` | Scorrimento contenuto interno (*ML Studio / Ardour*) | Espone in toolbar il motore `DragKind::SlipClip`: scorre audio/note dentro la clip tenendo fermi inizio e fine. |
| **7. Scrub / Audition** *(Pro)* | `7` / `Y` | Ascolto puntuale al cursore (*ML Studio*) | Trascinando su una clip/traccia riproduce l'audio o le note al cursore senza spostare il trasporto principale. |

*(Scelta UX intenzionale: nessun pulsante dedicato per `Delete/Gomma` in toolbar — `Click Dx` in Paint/Draw e il tasto `Canc` restano immediati, prevenendo cancellazioni accidentali.)*

#### Controlli Avanzati dei Cluster 3, 4 e 5
- **Cluster 3 — Snap & Edit:**
  - **Split-Button Snap (`[🧲 | Auto ▾]`):** click sulla calamita attiva/disattiva lo snap (`G`); click sulla freccia apre il menu completo (`Auto`, `1 Bar`, `1/2`, `1/4`, `1/8`, `1/16`, `1/32`, `1/8T`, `1/16T`, `Off`), con scelta **Rigido vs Magnetico** (stile Ardour) e **Snap ai Transienti** sulle Audio Row.
  - **Menu Contestuale `⚡ Edit ▾`:** espone in 1 click le azioni sulla selezione (*Taglia al Playhead*, *Duplica `Ctrl+D`*, *Consolida/Unisci MIDI `Ctrl+J`*, *Quantizza `Q`*, *Rendi Unica / Make Unique*, *Inverti / Normalizza Audio*, *Fluidifica Curva Gesti*).
  - **Controlli REC & Editing Timeline (Pro):** selettore compatto `Overdub | Take Comping`, `Punch I/O`, `Auto-Crossfade` (sfumatura automatica alla sovrapposizione di clip audio) e `Ripple Edit`.
- **Cluster 4 — Crea & Layer:**
  - **Bottone Unico `+ Crea ▾` (stile OpenDAW):** accorpa `+ Sezione`, `+ Clip MIDI`, `+ Importa Audio`, `+ Traccia Audio/MIDI` e `+ Corsia Automazione`, risparmiando spazio orizzontale rispetto a più bottoni separati.
  - **Toggle `[A] Automazioni`** e **Menu `≡ Tracce Globali ▾` (stile OpenDAW `Primary Tracks`):** accende/spegne le fasce compatte in testa alla griglia per `Sezioni`, `Accordi`, `Tempo/BPM` e `Marker`.
- **Cluster 5 — Storico, Zoom & Vista:**
  - `Undo / Redo` con tooltip dinamico che indica l'ultima azione annullabile (*"Annulla: Taglia Clip"*).
  - `Follow Playhead`, Zoom Orizzontale (`−`, `Fit (F)`, `+`), **Zoom Verticale Tracce (`↕`)**, `Zoom Selezione (Z)`, switch `Base | Pro` e freccia **Overflow `▶`** automatica.

#### Micro-Toolbar Interna del Detail Editor (Cassetto Basso `E`)
Il cassetto inferiore espone controlli contestuali dedicati al tipo di elemento aperto:
- **Piano Roll (Clip MIDI):** tool dedicati (`Draw`, `Paint`, `Select`, `Slice`, `Mute`), Snap indipendente del Piano Roll, `Scale Fold`, `Ghost Notes`, menu `Trasforma` (`Quantize %`, `Humanize`, `Strum`, `Legato`, `±1 Ottava`) e selettore corsia inferiore (`Velocity / CC / Gesti`).
- **Audio Editor (Clip Audio):** controlli diretti per `Gain`, `Fade In/Out + 5 Curve`, `Pitch`, `Reverse`, `Loop`, `Normalize`, `Follow BPM` e selettore rapido `Take`.
- **Refine Gesti 3D (Sotto-Corsia Automazioni):** accesso diretto a `Fluidifica (Smooth)`, `Fade In/Out Curva`, `Scala Min/Max`, `Step / Quantizza Ritmo`, `Inverti` e `Sovrapponi LFO`.

---

## Regola 6 — Roadmap Modulare C++ (Zero-Monolite `< 1.000` righe/file)

| Milestone | Obiettivo Principale | Moduli Coinvolti / Nuovi | Criterio di Verifica |
| :--- | :--- | :--- | :--- |
| **M1 — Filtro `SongMixer` & `● REC` Multi-Formato Reale** | Sincronizzazione Timeline esclusivamente dai canali `SongMixer` + Catena FX nell'header + registrazione audio reale dei canali Mixer + registrazione curve Mani 3D (`X/Y/Z`) + preview live immediata. | `MainComponent.cpp` (`syncTimelineTracksWithStudio`), `TimelineModel.h/.cpp` (`fxNodeIds`, `channelIndex`, `disconnectedFromMixer`), `TimelineRecorder.h/.cpp` (multi-channel audio tap + gesture queue), `AudioEngineCallback.cpp`, `CanvasAnimation.cpp`. | Collegando un synth + effetto + mano 3D al `SongMixer` e premendo `● REC` compaiono **subito** clip MIDI, Audio ROW e/o curva Mano 3D modificabili; un modulo scollegato dal Mixer non compare in `TIMELINE`. Build Release `exit 0`. |
| **M2 — Top Toolbar DAW a 5 Cluster, Palette 7 Tool & Layout a 3 Dock** | Top Toolbar a 5 cluster con icone vettoriali, Split-Button Snap, popup `+ Crea` / `⚡ Edit` / `Tracce Globali`, overflow `▶`, Hint Bar, 7 tool in griglia (`Smart`, `Paint`, `Cut`, `Mute`, `Range`, `Slip`, `Scrub`), Inspector sinistro (`I`), Cassetto Basso `Detail + Mixer Orizzontale` (`E`/`M`) e splitter ridimensionabili. | Nuovi: `TimelineToolbar.h/.cpp`, `TimelineInspectorDock.h/.cpp`, `TimelineMixerDrawer.h/.cpp`. Aggiornati: `TimelineModel.h/.cpp`, `TimelineView.h/.cpp`, `TimelineInteraction.cpp`, `TimelineInteractionDrag.cpp`, `TimelineTrackRenderer.cpp`. | Tutti i 7 tool operano con `Undo/Redo` coerente; zero sovrapposizioni toolbar tra `960px` e `1920px`; apertura/chiusura fluida dei dock (`I`, `E`, `M`) con fader, EQ, bypass FX e proprietà clip sincronizzati 1:1 con `STUDIO` e `SongMixer`. Tutti i file `< 1.000` righe; Build Release `exit 0`. |
| **M3 — Curve Gesti 3D Evolute & Picker Destro** | Modificatori non distruttivi su curve (`Smooth`, `Fade`, `Scala`, `Step/Quantizza`, `Inverti`, `LFO`), Link Pill con ricollega 1-click e Picker destro (`P`) per Pattern / Audio / Gesti 3D / Sample. | Nuovi: `TimelineGestureEditor.h/.cpp`, `TimelinePickerDock.h/.cpp`. Aggiornati: `TimelineTrackRenderer.cpp`, `TimelineContextMenu.cpp`. | Registrando la mano 3D si può applicare *Smooth* + *Fade Out*, ricollegare la curva a un altro parametro in 1 click e salvarla/trascinarla dal Picker destro (`P`). Build Release `exit 0`. |
| **M4 — Piano Roll Pro, Detail Micro-Toolbar & Persistenza Layout** | Micro-Toolbar dedicata nel Detail Editor (Piano Roll / Audio / Gesti), zoom/scroll H indipendente nel Piano Roll, multi-selezione note + marquee, Quantize (`Alt+Q`) / Strum (`Alt+S`) con live preview, pennello Velocity, Snap magnetico ibrido, Time-Range Ripple, persistenza preferenze layout (dock aperti, splitter, Base/Pro, snap) e audit contrasto Light/Dark `>= 4.5:1`. | `TimelineDetailEditor.cpp` (o split modulare `TimelinePianoRoll.h/.cpp`), `TimelineInteractionDrag.cpp`, `TimelineModel.h/.cpp`. | Micro-Toolbar contestuale completa per MIDI/Audio/Gesti; multi-selezione e zoom nel Piano Roll fluidi a 60fps; preview live Quantize/Strum con annullamento pulito; `Ctrl+Z` singolo step; stato layout persistito tra sessioni e contrasto `>= 4.5:1` in Light/Dark. Build Release `exit 0`. |
